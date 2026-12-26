// The LAN authority derives transient grants from the same scene queries as
// interactions. A mission may expose positions without exposing private state.
#pragma once
#include "../engine/network/visibility.hpp"
#include "simulation.hpp"

namespace top::range::lan {
enum class Detail { hidden,position,exterior,inspect,exam,owner };
// Built once per publication, independent of the number of connected peers.
// Keep positions from the current tick only. Never reuse a visibility decision.
struct Candidates {
    infantry::Body primary;
    std::vector<int> ground;
    std::vector<Box> bounds;
    static Box envelope(const infantry::Body& body) {
        auto p=body.joints.chest.o;
        Box box{p,p};
        body.sections([&](const infantry::Section& part){
            auto centre=part.joint.get().point(part.centre);
            float r=infantry::length(part.radius)+.001f;
            auto& a=box.lo; auto& b=box.hi;
            a={std::min(a.x,centre.x-r),std::min(a.y,centre.y-r),std::min(a.z,centre.z-r)};
            b={std::max(b.x,centre.x+r),std::max(b.y,centre.y+r),std::max(b.z,centre.z+r)};
        });
        return box;
    }
    void prepare(RangeState& s,const World& w) {
        primary=playerBody(s.player,w,s.inventory);
        primary.subject=!s.health.vitals.awake()?
            (s.health.vitals.life==infantry::Life::dead?Subject::dead:Subject::unconscious):Subject::friendly;
        bounds.resize(s.actors.size()+2);
        bounds[0]=envelope(primary);
        for(auto& body:s.actors.view().bodies) bounds.at(-1-body.host)=envelope(body);
        ground.clear();
        for(int i=0;i<s.inventory.count();++i) if(s.inventory.where(i)==Store::ground) ground.push_back(i);
    }
};
// Per connection, one pair of exact stationary rays per character. Never
// cache active cameras, dynamic obstructions, terrain or a permission result.
struct StaticRays {
    struct Ray { Vec end{}; float distance{}; bool valid{}; };
    std::vector<Ray> entries;
    Vec eye{};
    const Sight* scene{};
    size_t vertices{};
    void prepare(const Sight& geo,Vec origin,size_t count) {
        if(scene!=&geo || eye!=origin || vertices!=geo.vertexCount()) {
            entries.clear();
            eye=origin;
            scene=&geo;
            vertices=geo.vertexCount();
        }
        entries.resize(count*2);
    }
};
struct Audience {
    Visibility policy;
    int host{};
    Nearby nearby;
    bool crate{};
    std::vector<Detail> actors,cars,objects;
    std::vector<unsigned char> items;
    bool sameGrants(const Audience& b) const {
        return host==b.host && actors==b.actors && cars==b.cars && objects==b.objects && items==b.items;
    }
    Detail actor(int id) const {
        return id<0 && size_t(-1-id)<actors.size()?actors[-1-id]:Detail::hidden;
    }
    int known(int id) const {return actor(id)>=Detail::exterior?id:0;}
    // Only the authority provides active sensors, never a client position.
    struct View { Vec eye,axis; float cosine; };
    void gather(RangeState& s,const World& w,const Sight& geo,int slot,Visibility rules,
                std::span<const View> feeds={},const Candidates* shared=nullptr,StaticRays* cache=nullptr,bool observing=false) {
        policy=rules;
        auto& roster=s.actors;
        host=roster.get(slot).host;
        auto viewer=roster.placement(size_t(Store::supply-1-host)).subject;
        auto m=roster.motion(host);
        auto& kit=s.inventory;
        auto bodies=roster.view();
        bool exhaustive=!shared;
        Candidates ownSet;
        if(!shared) {ownSet.prepare(s,w); shared=&ownSet;}
        auto primary=shared->primary;
        primary.handle=roster.handle(slot);
        primary.host=Store::player;
        bodies.primary=&primary;
        Queries q{w,geo,{},s.objects,s.vehicles.enabled?&s.vehicles.truck:nullptr,&s.soil,s.vehicles.others};
        const bool awake=roster.actionPatient(host).vitals.awake();
        auto camera=m;
        if(m.seated) if(auto truck=s.vehicles.find(m.vehicleHost))
            stationView(camera,m,truck,host,observing,geo);
        const View own{camera.camera(),camera.gaze(),0};
        if(geo.outerGround) cache=nullptr;
        if(cache) cache->prepare(geo,own.eye,roster.size()+2);
        auto sees=[&](Vec p,int car=0,int object=-1,int index=-1) {
            auto clear=[&](View v) {
                Vec d=p-v.eye;
                float length=infantry::length(d);
                if(length<.01f) return true;
                d=d*(1/length);
                if(infantry::dot(d,v.axis)<v.cosine) return false;
                if(cache && index>=0 && v.eye==own.eye) {
                    auto& saved=cache->entries.at(index);
                    if(!saved.valid || saved.end!=p) saved={p,geo.trace(v.eye,d,length-.01f),true};
                    if(saved.distance>=0 || s.soil.trace(v.eye,d,length-.01f,0)>=0) return false;
                    return q.dynamicHit({},v.eye,d,length-.01f).distance<0;
                }
                auto hit=q.trace(v.eye,d,length-.01f);
                return hit.distance<0 || (car && hit.vehicleHost==car) || (object>=0 && hit.object==object);
            };
            return awake && (clear(own) || std::any_of(feeds.begin(),feeds.end(),clear));
        };
        auto focus=q;
        if(exhaustive) focus.actors=bodies;
        auto hit=awake && !m.aboard()?focus.trace(m.camera(),m.gaze(),2.15f):Hit{};
        if(!exhaustive && awake && !m.aboard()) {
            infantry::Contact nearest;
            float limit=2.15f;
            for(auto& b:bodies.bodies) {
                auto& body=bodies.visible(b);
                if(boxEntry(shared->bounds[-1-body.host],own.eye,own.axis,limit)>=0)
                    body.trace(own.eye,own.axis,0,limit,nearest);
            }
            if(nearest && (hit.distance<0 || nearest.distance<hit.distance))
                hit={nearest.distance,Surface::ordinary,nearest};
        }
        crate=hit.distance>=0 && hit.surface==Surface::crate;
        nearby.ids.clear(); nearby.soldier=0; nearby.sharedPack=-1;
        if(hit.object>=0 && crate) nearby.add(s.objects[hit.object].host);
        actors.assign(roster.size()+2,Detail::hidden);
        actors[-1-host]=Detail::owner;
        for(auto& b:bodies.bodies) {
            auto& body=bodies.visible(b);
            auto id=body.host;
            auto side=id==Store::player?Subject::friendly:roster.placement(size_t(Store::supply-1-id)).subject;
            auto relation=infantry::Actors::relation(viewer,side);
            auto& level=actors.at(-1-id);
            if(hit.body && hit.body.target==body.handle) {
                level=Detail::exterior;
                auto& patient=id==Store::player?s.health:roster.actionPatient(id);
                if(w.basicCare && !patient.wounds.empty() && patient.vitals.life!=infantry::Life::dead) {
                    auto peer=s.participants.find(slot);
                    level=Detail::inspect;
                    if(peer!=s.participants.end()) {
                        auto& care=peer->second.care;
                        if(care.current.target.host==id && (care.reportTicks>0 ||
                           (care.active() && care.supply>=0))) level=Detail::exam;
                    }
                }
                auto access=w.equipment(infantry::Actors::relation(viewer,body.subject));
                if(access==Access::full) nearby.soldier=id;
                if(access==Access::backpack) nearby.sharedPack=body.kit.bag;
            } else if(sees(body.joints.chest.o,0,-1,2*(-1-id)) || sees(body.joints.head.o,0,-1,2*(-1-id)+1)) level=Detail::exterior;
            else if(policy.mode==Awareness::all || (policy.mode==Awareness::friendly && relation==Subject::friendly))
                level=Detail::position;
        }
        for(auto& pair:s.rescues.pairs) if(pair.involves(host)) {
            int other=host==pair.helper?pair.patient:pair.helper;
            if(other<0 && size_t(-1-other)<actors.size()) actors[-1-other]=std::max(actor(other),Detail::exterior);
        }
        cars.resize(s.vehicles.size());
        for(size_t i=0;i<cars.size();++i) {
            auto& v=s.vehicles.at(i);
            cars[i]=v.seat(host)>=0 || (m.aboard() && m.vehicleHost==v.host)?Detail::owner:
                sees(v.body.pose.o,v.host)?Detail::exterior:policy.mode==Awareness::all?Detail::position:Detail::hidden;
        }
        objects.resize(s.objects.size());
        for(size_t i=0;i<objects.size();++i) {
            auto& o=s.objects[i];
            objects[i]=o.owner==host?Detail::owner:sees(o.center,0,int(i))?Detail::exterior:
                policy.mode==Awareness::all?Detail::position:Detail::hidden;
        }
        items.assign(kit.count(),0);
        Inventory::Scope scope(kit,host);
        for(int i:shared->ground) if(awake && sees(kit.placement(i)+Vec{0,.045f,0})) {
            items[i]=1;
            auto d=kit.placement(i)-own.eye;
            if(!m.aboard() && infantry::length(d)<=2.15f && infantry::dot(d,own.axis)>=.94f*infantry::length(d)) {
                nearby.add(i); items[i]=2;
            }
        }
        for(int i=0;i<kit.count();++i) {
            auto a=kit.where(i);
            if(a.slot==Store::none || a==Store::ground) continue;
            if(kit.accessible(a,nearby,crate)) items[i]=2;
            else if(a.slot>=Store::head && a.slot<=Store::ruck && known(a.host)) items[i]=1;
        }
    }
};
}
