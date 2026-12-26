// RangeState translates persistent roster IDs to this tick's movement inputs.
// Script orders use the same collision, fatigue and medical rules as other controllers.
#pragma once
#include "actors.hpp"
#include "mission_script.hpp"

namespace top::range {
inline void validateRoutes(const MissionScript& script,const infantry::Actors& actors,const World& world) {
    for(auto& [id,route]:script.routes) {
        if(!actors.resolve(id)) throw std::runtime_error("Unknown roster ID "+std::to_string(id));
        for(auto [x,z]:route.points)
            if(!world.terrain.contains(x,z,.001f))
                throw std::runtime_error("Waypoint outside terrain");
    }
}
inline void steer(MissionScript& script,const infantry::Actors& actors,
                  std::vector<infantry::MotionOrder>& orders) {
    if(!actors.active || actors.frozen) return;
    for(auto& [id,route]:script.routes) {
        auto target=actors.handle(id);
        if(std::any_of(orders.begin(),orders.end(),[&](auto& o){return o.target==target;})) continue;
        auto m=actors.motion(actors.get(id).host);
        if(m.aboard() || m.occupied() || !m.physical.stand()) continue;
        Input input;
        if(route.next<route.points.size()) {
            auto [x,z]=route.points[route.next];
            float dx=x-m.feet.x,dz=z-m.feet.z;
            if(dx*dx+dz*dz<.16f) {
                if(++route.next==route.points.size() && route.loop) route.next=0;
            } else {
                float angle=std::remainder(std::atan2(dx,-dz)-m.yaw,2*infantry::pi);
                input.mx=std::clamp(int(std::round(angle/.0022f)),-24,24);
                if(std::abs(angle)<.32f) input.keys=forward;
            }
        }
        // A zero intent holds the position instead of resuming the fixture patrol.
        if(actors.admit({target,actors.view().revision},input,true)!=Admission::accepted)
            throw std::runtime_error("Invalid mission motion target "+std::to_string(id));
        orders.push_back({target,input});
    }
}
}
