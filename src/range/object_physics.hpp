// crew.hpp and simulation.hpp use this file to advance held, moving and hinged objects against world constraints.
// It uses object_control.hpp to decide which physical interactions are in reach.
#pragma once
#include "object_control.hpp"

namespace top::range {
struct ObjectPhysics {
    Objects& list;
    const World& world;
    const CharacterMotion& player;
    infantry::BodyView actors;
    // Only unlatched panels respond to walking. Sum attempts before the
    // solver advances so opposite pushes can cancel in the same tick.
    static void leanOn(Objects& objects,const CharacterMotion& m,const Input& in) {
        Vec wish=m.ahead()*float(bool(in.keys&forward)-bool(in.keys&back))
                +m.lateral()*float(bool(in.keys&right)-bool(in.keys&left));
        if(!m.physical.conscious || !m.grounded || m.gripping()) return;
        for(auto& o:objects) {
            if(!o.has(hinged) || o.locked || o.latched || !o.touches(m.feet,m.eye+.14f,.39f)) continue;
            float force=-o.axes(wish).z;
            if(o.local(m.feet).z*force<=0) continue;
            o.driving=false;
            o.spin+=force*.23f*m.physical.energy();
        }
    }
    bool blocked(const PhysicalObject& next,const PhysicalObject& self) const {
        Vec c=next.center;
        if(std::max(std::abs(c.x),std::abs(c.z))+std::max(next.half.x,next.half.z)>world.terrain.limit ||
           c.y-next.half.y<world.terrain.ground(c.x,c.z)-.00001f) return true;
        if(next.touches(player.feet,player.eye+.14f) ||
           next.touches(player.camera()-Vec{0,.12f,0},.26f,.15f)) return true;
        for(auto& b:actors.bodies) if(next.intersects(b.hull)) return true;
        for(auto& b:world.solids) if(next.intersects(b)) return true;
        for(auto& b:list) if(&b!=&self && next.overlaps(b)) return true;
        return false;
    }
    // Bound tip travel as well as translation. Bisect the last step so a
    // stopped lid can still be used as a level support by a second object.
    bool sweep(PhysicalObject& o,Vec delta,float turn) const {
        float travel=infantry::length(delta)+std::abs(turn)*(o.half.x*2+o.half.z);
        if(travel==0) return true;
        int n=std::max(1,int(std::ceil(travel/.008f)));
        auto at=[&](float t) {
            auto next=o;
            next.center=next.center+delta*t;
            next.rotate(o.yaw+turn*t);
            return next;
        };
        for(int i=1;i<=n;++i) {
            auto next=at(float(i)/n);
            if(!blocked(next,o)) continue;
            float a=float(i-1)/n,b=float(i)/n;
            for(int j=0;j<10;++j) {
                float mid=(a+b)*.5f;
                if(blocked(at(mid),o)) b=mid; else a=mid;
            }
            o=at(a);
            return false;
        }
        o=at(1);
        return true;
    }
    void door(PhysicalObject& o) const {
        if(o.locked || o.latched) { o.spin=0; o.driving=false; return; }
        if(o.driving) o.spin=std::clamp((o.target-o.yaw)*10.f,-2.35f,2.35f);
        float next=std::clamp(o.yaw+.01f*o.spin,o.low,o.high);
        if(o.driving && std::abs(next-o.target)<.003f) next=o.target;
        if(!sweep(o,{},next-o.yaw)) { o.spin=0; o.driving=false; return; }
        if((o.yaw<=o.low && o.spin<=0) || (o.yaw>=o.high && o.spin>=0)) {
            o.driving=false;
            o.spin=0;
            if(!o.owner && o.yaw<=o.low) o.latched=true;
        }
        if(!o.owner && !o.driving) o.spin*=.92f;
        if(std::abs(o.spin)<.002f) o.spin=0;
    }
    int supportOf(const PhysicalObject& o) const {
        auto probe=o;
        probe.center.y-=.0002f;
        for(int i=0;i<int(list.size());++i)
            if(&list[i]!=&o && probe.overlaps(list[i])) return i;
        if(probe.touches(player.feet,player.eye+.14f)) return -2;
        for(auto& body:actors.bodies) if(probe.intersects(body.hull)) return -2;
        return -1;
    }
    // Inelastic normal impulse on a movable neighbour. The remaining
    // displacement is discarded, so impulses never skip the next sweep.
    void translate(PhysicalObject& o,float Vec::*axis,const Inventory& kit) {
        float& speed=o.velocity.*axis;
        Vec delta{};
        delta.*axis=speed*.01f;
        if(sweep(o,delta,0)) return;
        auto probe=o;
        probe.center.*axis+=std::copysign(.0002f,speed);
        for(auto& b:list) {
            if(&b==&o || !probe.overlaps(b)) continue;
            if(b.has(movable) && !b.owner) {
                float aMass=objectMass(o,kit),bMass=objectMass(b,kit);
                float& other=b.velocity.*axis;
                other=speed=(speed*aMass+other*bMass)/(aMass+bMass);
                b.sleeping=false;
                return;
            }
            if(b.has(hinged) && !b.locked && !b.latched && !b.owner) {
                Vec arm=o.center-b.pivot;
                Vec impulse{};
                impulse.*axis=speed*objectMass(o,kit);
                float inertia=4*b.kg*b.half.x*b.half.x/3;
                b.spin=std::clamp(b.spin+infantry::cross(arm,impulse).y/inertia,-5.f,5.f);
            }
            break;
        }
        speed=0;
    }
    void advance(const Manipulation& control,bool frozen) {
        for(auto& o:list) {
            if(o.secured) continue;
            if(o.owner && !(frozen && o.owner!=Store::player) &&
               std::find(control.participants.begin(),control.participants.end(),o.owner)==control.participants.end()) {
                o.owner=0;
                o.lowering=false;
                ++o.revision;
            }
            if(o.owner && frozen && o.owner!=Store::player) continue;
            if(o.has(hinged)) { door(o); continue; }
            if(!o.has(movable)) continue;
            if(o.sleeping && !o.owner) {
                if(o.support==-1) {
                    if(!world.terrain.soil || !world.terrain.soil->profile(o.center).depth) continue;
                    float h=world.terrain.ground(o.center.x,o.center.z);
                    if(std::abs(o.center.y-o.half.y-h)<.001f) continue;
                    if(h>o.center.y-o.half.y) o.center.y=h+o.half.y;
                }
                auto probe=o;
                probe.center.y-=.0002f;
                if(o.support>=0 ? probe.overlaps(list.at(o.support)) : blocked(probe,o)) continue;
            }
            o.sleeping=false;
            if(!o.owner) o.velocity.y=std::max(-40.f,o.velocity.y-.0981f);
            if(!sweep(o,{},.01f*o.spin)) o.spin=0;
            auto& v=o.velocity;
            translate(o,&Vec::x,control.kit);
            translate(o,&Vec::z,control.kit);
            if(!sweep(o,{0,.01f*v.y,0},0)) {
                bool down=v.y<0;
                v.y=0;
                if(!o.owner && down) {
                    float speed=std::sqrt(length2(v.x,v.z));
                    float friction=o.friction;
                    auto soil=world.terrain.soil;
                    if(soil && soil->profile(o.center).depth && supportOf(o)==-1) {
                        ContactPatch patch{o.center,o.frame().z,2*o.half.z,2*o.half.x,
                                           9.81f*objectMass(o,control.kit),speed,.01f};
                        auto road=Road::sample(o.center,soil,patch.pressure());
                        friction=friction*road.grip+road.resistance;
                        if(speed>.01f) soil->submit(patch);
                    }
                    float factor=std::max(0.f,1-.0981f*friction/std::max(.0001f,speed));
                    v=v*factor;
                    o.spin*=.9f;
                    if(std::abs(o.spin)<.01f) o.spin=0;
                    o.sleeping=o.spin==0 && factor==0;
                } else if(o.owner && down && o.lowering) o.sleeping=true;
                if(o.sleeping) {
                    o.support=supportOf(o);
                    if(o.support==-1 && world.terrain.soil)
                        world.terrain.soil->submit({o.center,o.frame().z,2*o.half.z,2*o.half.x,
                            9.81f*objectMass(o,control.kit),0,.35f});
                }
            }
        }
    }
};
} // namespace top::range
