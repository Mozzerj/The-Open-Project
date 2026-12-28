// simulation.hpp uses this file to test visibility and supported placement of dropped equipment.
// It uses queries.hpp to compare terrain, body, vehicle and object intersections.
#pragma once
#include "queries.hpp"

namespace top::range {
// Small loose items rest on support surfaces. The authority chooses the
// position. A client can request an item, never supply its coordinates.
struct GroundItems {
    const Player& player;
    const Inventory& kit;
    Queries queries;
    static float radius(Item k) {
        // Both versions of a garment reserve the same footprint, so an
        // exchange can safely reuse the exact support point.
        if(wearable(itemDefaults()[int(k)].socket)) return .44f;
        switch(k) {
            case Item::rifle: return .43f;
            case Item::helmet: case Item::tools: return .20f;
            case Item::mag: case Item::brake: case Item::reflex: return .10f;
            default: return .14f;
        }
    }
    bool visible(Vec p,bool looking) const {
        Vec d=p+Vec{0,.045f,0}-player.camera();
        float dist=infantry::length(d);
        if(dist>2.15f || dist<.001f) return false;
        Vec ray=d*(1/dist);
        if(looking && infantry::dot(player.gaze(),ray)<.94f) return false;
        return queries.trace(player.camera(),ray,dist-.01f).distance<0;
    }
    void remains(Nearby& result) const {
        auto access=queries.world.equipment(Subject::dead);
        if(access==Access::denied)return;
        for(auto& r:kit.remains)if(r.host && visible(r.point,true)){
            if(access==Access::full)result.soldier=r.host;
            else result.sharedPack=kit.first({Store::ruck,r.host});
            break;
        }
    }
    Nearby nearby() const {
        Nearby result;
        remains(result);
        for(int i=0;i<kit.count();++i)
            if(kit.where(i)==Store::ground && visible(kit.placement(i),true)) result.add(i);
        return result;
    }
    bool fits(Vec p,float r) const {
        const auto& world=queries.world;
        if(!world.terrain.contains(p.x,p.z,r)) return false;
        auto overlaps=[&](const Box& b) {
            return b.hi.y>p.y+.005f && b.lo.y<p.y+.35f &&
                   p.x+r>b.lo.x && p.x-r<b.hi.x && p.z+r>b.lo.z && p.z-r<b.hi.z;
        };
        for(auto& o:queries.objects) if(o.touches(p,.35f,r)) return false;
        for(const auto& box:world.solids) if(overlaps(box)) return false;
        if(queries.actors.anyHull([&](Box b,size_t){return overlaps(b);})) return false;
        for(int i=0;i<kit.count();++i) if(kit.where(i)==Store::ground) {
            Vec d=p-kit.placement(i);
            float gap=r+radius(kit.kind(i));
            if(std::abs(d.y)<.35f && length2(d.x,d.z)<gap*gap) return false;
        }
        return true;
    }
    std::optional<Vec> place(int id) const {
        if(!player.grounded || id<0 || id>=kit.count()) return {};
        Vec right=player.lateral(),ahead{right.z,0,-right.x};
        float r=radius(kit.kind(id));
        for(float distance:{.91f,.59f,1.22f,.12f}) for(float offset:{0.f,.30f,-.30f,.61f,-.61f,.91f,-.91f}) {
            if(length2(distance,offset)<(.32f+r)*(.32f+r)) continue;
            Vec p=player.feet+ahead*distance+right*offset;
            Vec start=p+Vec{0,.35f,0};
            auto floor=queries.trace(start,{0,-1,0},.70f);
            if(floor.distance<0 || floor.body || floor.object>=0) continue;
            p.y=start.y-floor.distance;
            if(!fits(p,r) || !visible(p,false)) continue;
            bool supported=true;
            for(float dx:{-r,r}) for(float dz:{-r,r}) {
                auto edge=queries.trace(p+Vec{dx,.06f,dz},{0,-1,0},.12f);
                if(edge.distance<0 || edge.body) supported=false;
            }
            if(supported) return p;
        }
        return {};
    }
    GroundAccess access(Transfer t) const {
        if(t.id<0 || t.id>=kit.count()) return {};
        // Check both endpoints. Access to one bag never grants access to
        // another, even when a transfer goes directly between the two.
        GroundAccess result;
        auto probe=[&](int id) {
            if(kit.valid(id) && kit.where(id)==Store::ground && visible(kit.placement(id),true))
                result.nearby.add(id);
        };
        if(t.from==Store::ground) probe(t.id);
        for(auto slot:{t.from,t.to}) while(kit.owner(slot)>=0) {
            probe(slot.host);
            slot=kit.where(slot.host);
        }
        if(t.to==Store::ground) {
            if(t.target>=0) probe(t.target);
            else result.placement=place(t.id);
        }
        return result;
    }
};
} // namespace top::range
