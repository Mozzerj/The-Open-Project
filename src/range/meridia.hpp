// Scene loading, terrain workers and the survey sample the same immutable world lattice.
// It uses koivu.hpp to combine survey relief, erosion and road detail into playable terrain.
#pragma once
#include "koivu.hpp"
#include "population.hpp"

namespace top::range::island {
// Embed the local road datum in the survey. This samples an immutable
// base lattice only. Mission soil edits stay with the live simulation.
struct Meridia {
    Plan plan;
    float roadLevel=survey(plan,float(plan.origin.x),float(plan.origin.z)).land.metres;
    Landmarks landmarks=populate(*this);
    float elevation(int x,int z) const {
        int u=x-plan.origin.x,v=z-plan.origin.z;
        if(!plan.forestry) return survey(plan,float(x),float(z)).land.metres;
        int outside=std::max(std::abs(u),std::abs(v))-koivu::radius;
        if(outside<=0) return roadLevel+koivu::node(u,v);
        float base=survey(plan,float(x),float(z)).land.metres;
        if(outside>=edge) return base;
        float f=float(outside)/edge;
        float local=roadLevel+koivu::node(u,v);
        return local+(base-local)*f*f*(3-2*f);
    }
};
// Session assets are frozen before scene construction. Workers share read-only data.
inline const Meridia& activeMap() {
    static const Meridia map=[]{
        Meridia value;
        if(resources.surveyRevision && resources.surveyRevision!=value.plan.revision)
            throw std::runtime_error("Map changed during load");
        return value;
    }();
    return map;
}
inline float localNode(int x,int z) {
    auto& map=activeMap();
    if(map.plan.forestry && std::max(std::abs(x),std::abs(z))<=koivu::radius) return koivu::node(x,z);
    return map.elevation(x+map.plan.origin.x,z+map.plan.origin.z)-map.roadLevel;
}
inline Terrain surface() {
    auto& p=activeMap().plan;
    return Terrain{localNode,float(p.half-2),nullptr,p.origin.x,p.origin.z,true,&activeMap().landmarks};
}
// The native benchmark and headless route checks sample the identical path.
// Altitude follows terrain or sea level, whichever is higher.
inline Player flightView(const Flight& route,int frame) {
    auto& map=activeMap();
    float t=float(frame)/(route.frames-1);
    auto x=std::lerp(float(route.from.x),float(route.to.x),t)-map.plan.origin.x;
    auto z=std::lerp(float(route.from.z),float(route.to.z),t)-map.plan.origin.z;
    Player p{};
    p.armed=false;
    p.eye=0;
    p.feet={x,std::max(-map.roadLevel,surface().ground(x,z))+route.altitude,z};
    p.yaw=std::atan2(float(route.to.x-route.from.x),float(route.from.z-route.to.z));
    p.pitch=-.37f;
    return p;
}
// Beyond the pinned triangles, cross each 2 m grid line and diagonal.
// Height is linear between crossings, so solve the first intersection exactly.
inline float ray(Vec eye,Vec dir,float limit,float start) {
    auto terrain=surface();
    auto local=[](Vec p){return std::max(std::abs(p.x),std::abs(p.z))<=koivu::radius;};
    if(local(eye) && local(eye+dir*limit)) return -1;
    // Bound each broad-phase query even on very long oblique sight lines.
    float hit=-1;
    if(terrain.landmarks && !terrain.landmarks->cells.empty())
        for(float t=start;t<limit;t+=64) {
            Vec p=eye+dir*t,q=eye+dir*std::min(limit,t+64);
            terrain.landmarks->visit(std::min(p.x,q.x)-24,std::min(p.z,q.z)-24,
                                     std::max(p.x,q.x)+24,std::max(p.z,q.z)+24,
              [&](const Landmark& item){
                if(!item.solid()) return;
                float d=boxEntry(item.bounds,eye,dir,limit,start);
                if(d>=0) hit=limit=d;
              });
        }
    auto gap=[&](Vec p){return p.y-terrain.ground(p.x,p.z);};
    while(start<limit) {
        Vec p=eye+dir*start;
        float end=limit;
        auto edge=[&](float x,float dx){
            if(std::abs(dx)<1e-7f) return;
            float next=dx>0 ? std::floor(x*.5f+.00001f)+1 : std::ceil(x*.5f-.00001f)-1;
            end=std::min(end,start+(2*next-x)/dx);
        };
        edge(p.x,dir.x); edge(p.z,dir.z); edge(p.x-p.z,dir.x-dir.z);
        if(end<=start) end=std::nextafter(start,limit);
        Vec q=eye+dir*end;
        if((!local(p) || !local(q)) && terrain.contains((p.x+q.x)*.5f,(p.z+q.z)*.5f)) {
            float a=gap(p),b=gap(q);
            if(a==0) return start;
            if(a*b<=0) return start+(end-start)*a/(a-b);
        }
        start=end;
    }
    return hit;
}
}
