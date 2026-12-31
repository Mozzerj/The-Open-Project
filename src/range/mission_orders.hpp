// RangeState translates persistent roster IDs to this tick's movement inputs.
// Script orders use the same collision, fatigue and medical rules as other controllers.
#pragma once
#include "actors.hpp"
#include "mission_script.hpp"
#include "../game/ai/steering.hpp"

namespace top::range {
inline void validateRoutes(const MissionScript& script,const infantry::Actors& actors,const World& world) {
    for(auto& [id,order]:script.drivers) {
        if(!actors.resolve(id) || (order.leader && !actors.resolve(order.leader)))
            throw std::runtime_error("Unknown driver or leader "+std::to_string(id));
        for(auto [x,z]:order.path.points)
            if(!world.terrain.contains(x,z,.001f)) throw std::runtime_error("Vehicle waypoint outside terrain");
    }
    for(auto& [id,route]:script.routes) {
        if(!actors.resolve(id)) throw std::runtime_error("Unknown roster ID "+std::to_string(id));
        for(auto [x,z]:route.points)
            if(!world.terrain.contains(x,z,.001f))
                throw std::runtime_error("Waypoint outside terrain");
    }
}
inline void steer(MissionScript& script,const infantry::Actors& actors,
                  std::vector<infantry::MotionOrder>& orders,const World& world,
                  nav::Cache& cache,ai::Knowledge& data,int64_t now,const auto& participants) {
    if(!actors.active || actors.frozen) return;
    for(auto& [id,route]:script.routes) {
        auto owner=participants.find(id);
        if(owner!=participants.end() && owner->second.connected)continue;
        auto target=actors.handle(id);
        if(std::any_of(orders.begin(),orders.end(),[&](auto& o){return o.target==target;})) continue;
        auto m=actors.motion(actors.get(id).host);
        if(m.aboard() || m.occupied() || !m.physical.stand()) continue;
        Input input;
        auto& settings=assets().perception.navigation;
        size_t i=target.slot;
        bool use=settings.enabled() && i<data.routes.size();
        if(use && route.points.empty())data.routes[i]={};
        if(route.next<route.points.size()) {
            auto [x,z]=route.points[route.next];
            float dx=x-m.feet.x,dz=z-m.feet.z;
            bool elevated=use && route.next<settings.floors[i].size() &&
                settings.patrol[i][route.next].x==x && settings.patrol[i][route.next].z==z;
            float floor=elevated?settings.floors[i][route.next]:0;
            if(dx*dx+dz*dz<.16f && (!elevated || std::abs(m.feet.y-floor)<.15f)) {
                if(use)data.routes[i].status=nav::Status::reached;
                if(++route.next==route.points.size() && route.loop) route.next=0;
            } else if(use){
                auto& p=settings.profiles[settings.assignment[i]];
                // A combat interruption replaces this order. Leave the route
                // inactive so its stuck timeout excludes time spent fighting.
                bool busy=i<data.choices.size() && data.choices[i].task!=ai::Task::duty;
                if(!p.vehicle && !busy)nav::follow(cache,world,p,data.routes[i],m,{x,floor,z},input,now,data.routes,i,elevated);
            } else {
                float angle=std::remainder(std::atan2(dx,-dz)-m.yaw,2*infantry::pi);
                input.mx=std::clamp(int(std::round(angle/.0022f)),-24,24);
                if(std::abs(angle)<.32f) input.keys=forward;
            }
        }
        // Patrol readiness goes through the ordinary weapon toggle. A combat
        // decision can still replace this order before the weapon tick.
        if(infantry::person().gait.patrolLow && route.loop && m.armed && !m.lowReady &&
           !m.crossing.active() && !m.pulling() && !m.reloadPose)input.keys|=toggleReady;
        // A zero intent holds the position instead of resuming the fixture patrol.
        if(actors.admit({target,actors.view().revision},input,true)!=Admission::accepted)
            throw std::runtime_error("Invalid mission motion target "+std::to_string(id));
        orders.push_back({target,input});
    }
}
// Only initial placement bypasses boarding. CrewStep owns all later movement,
// health, handovers and attachments, including for a mission without a player.
inline void startCrew(MissionScript& script,infantry::Actors& actors,VehiclePhysics& fleet,const World& world) {
    for(auto [id,index,seat]:script.seats) {
        if(!actors.resolve(id) || size_t(index)>=fleet.size()) throw std::runtime_error("Unknown seat actor or vehicle");
        auto& v=fleet.at(index);
        int host=actors.get(id).host;
        auto m=actors.motion(host);
        if(m.aboard() || seat>=v.spec().capacity || !v.seatEnabled(seat) || v.occupants[seat])
            throw std::runtime_error("Invalid or occupied initial seat for actor "+std::to_string(id));
        v.occupants[seat]=host;
        m.seated=true;
        m.vehicleHost=v.host;
        m.deck=v.spec().seats[seat];
        m.passengerEye=v.body.pose.point(m.deck);
        m.feet=m.passengerEye-v.body.pose.y*.78f;
        m.eye=.78f;
        m.yaw=vehicleYaw(v)-v.spec().facing(seat);
        if(!seat) {
            v.driving.assign(host);
            v.startEngine();
            v.direction=1;
            v.park=false;
        }
        actors.relocate(host,m,world);
    }
    script.seats.clear();
}

// Route speed is signed metres per second. The controller only emits normal
// pedals. Explicit controller inputs win, and a missing leader means stop.
inline void driveRoutes(MissionScript& script,const infantry::Actors& actors,const VehiclePhysics& fleet,
        const Sight& sight,const Objects& objects,const Player* player,std::vector<infantry::MotionOrder>& orders) {
    if(!actors.active || actors.frozen) return;
    for(auto& [id,order]:script.drivers) {
        auto target=actors.handle(id);
        if(std::any_of(orders.begin(),orders.end(),[&](auto& o){return o.target==target;})) continue;
        auto host=actors.get(id).host;
        auto v=fleet.find(actors.motion(host).vehicleHost);
        if(!v || v->driving.owner!=host) continue;
        auto& f=v->body.pose;
        auto& path=order.path;
        Input in{};
        auto& d=in.drive;
        if(path.points.empty()) {
            if(!v->spec().wing) throw std::runtime_error("Flight controls require a fixed-wing pilot station");
            d.throttle=std::max(0.f,order.power);
            d.brake=std::max(0.f,-order.power);
            d.steer=order.steering;
            d.elevator=order.elevator;
            d.aileron=order.aileron;
            d.pedal=order.rudder;
            d.gearUp=order.gearUp;
            orders.push_back({target,in});
            continue;
        }
        float speed=std::abs(order.speed);
        bool reverse=order.speed<0;
        Vec forward=f.z*(reverse?-1.f:1.f);
        while(path.next<path.points.size()) {
            auto [x,z]=path.points[path.next];
            Vec delta{x-f.o.x,0,z-f.o.z};
            float distance=infantry::length(delta);
            if(distance<1.2f) { ++path.next; continue; }
            d.steer=std::clamp(-infantry::dot(delta,f.x)*1.3f/distance,-1.f,1.f);
            if(path.next+1==path.points.size()) speed=std::min(speed,distance*.65f);
            break;
        }
        if(path.next==path.points.size()) speed=0;
        auto leader=order.leader?fleet.find(actors.motion(actors.get(order.leader).host).vehicleHost):nullptr;
        if(order.leader) {
            if(!leader || leader==v || leader->driving.owner!=actors.get(order.leader).host) speed=0;
            else {
                auto delta=leader->body.pose.o-f.o;
                float gap=infantry::length(delta)-leader->spec().halfLength-v->spec().halfLength;
                if(infantry::dot(delta,forward)<=0 || gap<=order.gap) speed=0;
                else speed=std::min(speed,(gap-order.gap)*.85f);
            }
        }
        auto obstacle=[&](Vec centre,float radius,float gap) {
            Vec delta=centre-f.o;
            float along=infantry::dot(delta,forward);
            if(along<=0 || std::abs(delta.y)>3 || std::abs(infantry::dot(delta,f.x))>v->spec().halfWidth+radius) return;
            speed=std::min(speed,std::max(0.f,(along-v->spec().halfLength-radius-gap)*.85f));
        };
        for(size_t i=0;i<fleet.size();++i) {
            auto& other=fleet.at(i);
            if(&other!=v) obstacle(other.body.pose.o,other.spec().halfLength,&other==leader?order.gap:1);
        }
        for(auto& b:actors.view().bodies) if(!actors.motion(b.host).aboard()) obstacle(b.hull.lo+(b.hull.hi-b.hull.lo)*.5f,.45f,1);
        if(player && !player->aboard()) obstacle(player->feet,.45f,1);
        for(auto& o:objects) if(!o.secured) obstacle(o.center,std::max(o.half.x,o.half.z),1);
        float reach=v->spec().halfLength+1+v->speed()*v->speed()*.18f;
        if(sight.trace(f.o,forward,reach)>=0) speed=0;
        float error=speed-infantry::dot(v->body.velocity,forward);
        d.brake=speed<=.05f?1:saturate(-error*.45f);
        if(!d.brake) {
            d.reverse=reverse && error>0;
            if(!reverse) d.throttle=saturate(error*.4f);
            // Ground route following requests taxi power. Only an explicit
            // pilot command can request maximum thrust for the takeoff roll.
            if(auto wing=v->spec().wing.get()) d.throttle*=wing->taxiThrust/v->spec().thrustN;
        }
        orders.push_back({target,in});
    }
}
}
