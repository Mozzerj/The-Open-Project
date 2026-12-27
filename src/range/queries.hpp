// cabin.hpp and ground_items.hpp use this file to compare terrain, body, vehicle and object intersections.
// It uses world.hpp to resolve movement and terrain queries against static and live obstacles.
#pragma once
#include "world.hpp"
#include "sight.hpp"
#include "soldier.hpp"

namespace top::range {
struct Hit {
    float distance=-1;
    Surface surface{};
    infantry::Contact body{};
    int object=-1,vehiclePart=-1,vehicleHost=0;
    Vec normal{};
};

// Non-owning view, valid for the current stage. Scenery wins equal distances.
struct Queries {
    const World& world;
    const Sight& geometry;
    infantry::BodyView actors{};
    ObjectView objects{};
    const Truck* vehicle{};

    const Soil* surface{};
    std::span<const Truck> extra{};
    float scenery(Vec eye,Vec direction,float limit,float minimum=0,Surface* type=nullptr,Vec* normal=nullptr) const {
        float d=geometry.trace(eye,direction,limit,minimum,type,normal);
        if(auto soil=surface ? surface : world.terrain.soil) {
            float t=soil->trace(eye,direction,d<0 ? limit : d,minimum);
            if(t>=0 && (d<0 || t<d)) { if(type) *type=Surface::ordinary; if(normal) *normal={}; return t; }
        }
        return d;
    }
    Hit trace(Vec origin,Vec dir,float limit,float minimum=0,int ignore=0,bool normals=false) const {
        Hit result;
        result.distance=scenery(origin,dir,limit,minimum,&result.surface,normals?&result.normal:nullptr);
        return dynamicHit(result,origin,dir,limit,minimum,ignore,normals);
    }
    // Observation rays can reuse a hit on immutable triangles while always
    // retesting live objects and vehicles, including newly closed doors.
    Hit dynamicHit(Hit result,Vec origin,Vec dir,float limit,float minimum=0,int ignore=0,bool normals=false) const {
        for(int i=0;i<int(objects.size());++i) {
            auto& o=objects[i];
            float d=o.trace(origin,dir,limit,minimum);
            if(d>=0 && (result.distance<0 || d<result.distance))
                result={d,o.has(storage) && !o.owner ? Surface::crate : Surface::ordinary,{},i};
        }
        auto test=[&](const Truck* truck) {
            int part=-1;
            Vec normal;
            float d=truck->trace(origin,dir,limit,minimum,part,normals?&normal:nullptr);
            if(d>=0 && (result.distance<0 || d<result.distance))
                result={d,Surface::ordinary,{},-1,part,truck->host,normal};
        };
        if(auto truck=vehicle ? vehicle : world.truck) test(truck);
        for(auto& other:extra.empty()?world.otherVehicles:extra) test(&other);
        if(!actors.bodies.empty()) {
            auto body=actors.trace(origin,dir,limit,minimum,ignore);
            if(body && (result.distance<0 || body.distance<result.distance))
                return {body.distance,Surface::ordinary,body};
        }
        return result;
    }
    // Probe the requested pose even while the rendered weapon is down.
    // Otherwise lowering clears the obstruction and raises it again each tick.
    bool obstructed(Vec eye,Vec dir,Vec offset,float margin) const {
        float length=std::sqrt(length2(offset.x,offset.z)+offset.y*offset.y);
        if (scenery(eye,offset*(1/length),length+margin)>=0) return true;
        if(auto truck=vehicle ? vehicle : world.truck) {
            int part;
            if(truck->trace(eye,offset*(1/length),length+margin,0,part)>=0) return true;
        }
        for(auto& other:extra.empty()?world.otherVehicles:extra) {
            int part;
            if(other.trace(eye,offset*(1/length),length+margin,0,part)>=0) return true;
        }
        // The receiver and barrel run parallel to the view, offset from
        // the eye. Give this segment width, including at the edge of cover.
        Vec start=eye+offset-dir*.60f;
        constexpr Vec pad{.04f,.04f,.04f};
        for (const auto& box:world.solids)
            if (boxEntry({box.lo-pad,box.hi+pad},start,dir,.60f+margin)>=0) return true;
        if(blockedByObject(objects,eye,offset*(1/length),length+margin) ||
           blockedByObject(objects,start,dir,.60f+margin,.04f)) return true;
        if(actors.trace(eye,offset*(1/length),length+margin) ||
           actors.trace(start,dir,.60f+margin)) return true;
        return scenery(start,dir,.60f+margin)>=0;
    }
};
} // namespace top::range
