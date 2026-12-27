// The fixed-step authority transports local clouds. Collision queries use the
// current world, so openings and moving cover require no second obstacle map.
#pragma once
#include "air_state.hpp"
#include "queries.hpp"
namespace top::range {
inline Vec airWind(const World& w,Vec p) {
    auto soil=w.terrain.soil;
    if(!soil || !soil->weather.layout) return assets().wind;
    auto a=soil->weather.air(p.x,p.z);
    return {a.windX,0,a.windZ};
}
inline void transport(AirState& air,const Queries& scene,const AirProfiles& rules) {
    constexpr float dt=.1f;
    // Keep the parcel in the accessible interval on each axis. A clipped
    // side can expand again when the obstacle moves or a door opens.
    auto advance=[&](Cloud& c) {
        auto& m=rules.media[int(c.kind)];
        c.age+=dt;
        c.extinction*=std::exp(-m.decay*dt);
        if(c.extinction<.018f || c.age>=90) return true;
        auto wind=airWind(scene.world,c.p);
        Vec delta=(wind*m.wind+Vec{0,m.rise,0})*dt;
        float stride=infantry::length(delta);
        if(stride>.001f) {
            Vec dir=delta*(1/stride);
            auto hit=scene.trace(c.p,dir,stride+.025f);
            c.p=c.p+dir*(hit.distance>=0?std::max(0.f,hit.distance-.025f):stride);
        }
        auto axis=[&](Vec d,float& r) {
            float next=std::min(5.f,r+dt*m.growth/(1+.32f*c.age));
            auto reach=[&](float sign) {
                float dist=scene.trace(c.p,d*sign,next+.015f).distance;
                return dist<0 ? next : std::max(.01f,dist-.015f);
            };
            float low=reach(-1),high=reach(1);
            c.p=c.p+d*((high-low)*.5f);
            r=.5f*(low+high);
        };
        axis({0,1,0},c.radius.y);
        axis({1,0,0},c.radius.x);
        axis({0,0,1},c.radius.z);
        return false;
    };
    std::erase_if(air.clouds,advance);
}
}
