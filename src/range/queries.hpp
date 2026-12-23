#pragma once
#include "sight.hpp"
#include "soldier.hpp"

namespace top::range {
struct Hit {
    float distance=-1;
    Surface surface{};
    infantry::Contact body{};
};

// Non-owning view, valid for the current stage. Scenery wins equal distances.
struct Queries {
    const World& world;
    const Sight& geometry;
    const infantry::Depot* depot=nullptr;

    Hit trace(Vec origin,Vec dir,float limit,float minimum=0) const {
        Hit result;
        result.distance=geometry.trace(origin,dir,limit,minimum,&result.surface);
        if(depot) {
            auto body=depot->trace(origin,dir,limit,minimum);
            if(body.index>=0 && (result.distance<0 || body.distance<result.distance))
                return {body.distance,Surface::ordinary,body};
        }
        return result;
    }
    // Probe the requested pose even while the rendered weapon is down.
    // Otherwise lowering clears the obstruction and raises it again each tick.
    bool obstructed(Vec eye,Vec dir,Vec offset,float margin) const {
        float length=std::sqrt(length2(offset.x,offset.z)+offset.y*offset.y);
        if (geometry.trace(eye,offset*(1/length),length+margin)>=0) return true;
        // The receiver and barrel run parallel to the view, offset from
        // the eye. Give this segment width, including at the edge of cover.
        Vec start=eye+offset-dir*.60f;
        constexpr Vec pad{.04f,.04f,.04f};
        for (const auto& box:world.solids)
            if (boxEntry({box.lo-pad,box.hi+pad},start,dir,.60f+margin)>=0) return true;
        if(depot && (depot->trace(eye,offset*(1/length),length+margin).index>=0 ||
                     depot->trace(start,dir,.60f+margin).index>=0)) return true;
        return geometry.trace(start,dir,.60f+margin)>=0;
    }
};
} // namespace top::range
