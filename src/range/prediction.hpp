// Guest sessions replay unacknowledged walking commands through World and
// interpolate received transforms. No guest advances weapons, Jolt or soil.
#pragma once
#include "simulation.hpp"
#include <deque>

namespace top::range::lan {
struct Prediction {
    std::deque<std::pair<int,Input>> pending;
    std::optional<World> level;
    std::vector<Box> people;
    Vec correction{};
    int remaining{};
    struct Remote { int host; Player start,goal; };
    std::vector<Remote> bodies;
    std::vector<Truck> previous,cars;
    Vec eye{},destination{};
    bool seated{};
    void walk(RangeState& state,const World& world,Input input) {
        auto& m=state.player;
        if(!m.physical.conscious || state.actors.frozen) return;
        if(m.seated) {
            // Predict controls, never contacts or committed chassis physics.
            for(size_t i=0;i<state.vehicles.size();++i) {
                auto& v=state.vehicles.at(i);
                if(v.host!=m.vehicleHost || v.driving.owner!=Store::player ||
                   input.driveGeneration!=v.driving.generation || !m.physical.hands()) continue;
                float axis=input.keys&(right|left)?float(bool(input.keys&right))-float(bool(input.keys&left)):input.drive.steer;
                v.steerStep(axis);
                float before=m.seatLook;
                m.seatLook=std::clamp(before+.0022f*input.mx,-1.86f,1.86f);
                m.yaw+=m.seatLook-before;
                m.pitch=std::clamp(m.pitch-.0022f*input.my,-1.2f,.85f);
            }
            return;
        }
        if(m.occupied()) return;
        if(!level) level.emplace(world);
        level->dynamic=state.objects;
        level->terrain.soil=&state.soil;
        level->truck=state.vehicles.enabled?&state.vehicles.truck:nullptr;
        level->otherVehicles=state.vehicles.others;
        people.clear();
        for(auto& body:state.actors.view().bodies) people.push_back(body.hull);
        input.keys&=validKeys&~reset;
        input.selectOptics=input.selectRifle=false;
        m.movementKeys(input);
        level->tick(m,input,people,state.inventory.load(true)*.001f,false);
    }
    void advance(RangeState& state,const World& world,int tick,Input input,bool enabled) {
        if(enabled) {
            if(pending.size()>=100) pending.pop_front();
            pending.emplace_back(tick,input);
            walk(state,world,input);
        }
        correction=correction*.7f;
    }
    void before(RangeState& state) {
        bodies.clear();
        for(auto& b:state.actors.view().bodies)
            bodies.push_back({b.host,state.actors.motion(b.host),{}});
        previous.clear();
        for(size_t i=0;i<state.vehicles.size();++i) previous.push_back(state.vehicles.at(i));
        eye=state.player.passengerEye;
        seated=state.player.aboard();
    }
    void reconcile(RangeState& state,const World& world,int ack,int steps,Vec predicted,bool first) {
        while(!pending.empty() && pending.front().first<=ack) pending.pop_front();
        for(auto& entry:pending) walk(state,world,entry.second);
        Vec error=predicted-state.player.feet;
        correction=(!first && steps && !state.player.occupied() && infantry::length(error)<.45f) ? error : Vec{};
        remaining=first ? 0 : steps;
        if(!remaining) return;
        for(auto& b:bodies) b.goal=state.actors.motion(b.host);
        cars.clear();
        for(size_t i=0;i<state.vehicles.size();++i) cars.push_back(state.vehicles.at(i));
        destination=state.player.passengerEye;
    }
    static void blendFrame(infantry::Frame& a,const infantry::Frame& b,float t) {
        if(t>=1 || infantry::dot(a.z,b.z)<0) { a=b; return; }
        a.o=infantry::blend(a.o,b.o,t);
        a.z=infantry::unit(infantry::blend(a.z,b.z,t));
        a.x=infantry::unit(infantry::cross(infantry::blend(a.y,b.y,t),a.z));
        a.y=infantry::cross(a.z,a.x);
    }
    void smooth(RangeState& state,const World& world) {
        if(!remaining) return;
        float t=1.f/remaining--;
        for(auto& b:bodies) {
            auto& from=b.start;
            auto& to=b.goal;
            if(!to.physical.stand() || to.occupied() || infantry::length(to.feet-from.feet)>2) continue;
            from.feet=infantry::blend(from.feet,to.feet,t);
            from.yaw+=std::remainder(to.yaw-from.yaw,2*infantry::pi)*t;
            auto display=to;
            display.feet=from.feet;
            display.yaw=from.yaw;
            state.actors.relocate(b.host,display,world);
        }
        for(size_t i=0;i<cars.size();++i) {
            auto& a=previous[i];
            auto& b=cars[i];
            if(infantry::length(b.body.pose.o-a.body.pose.o)>6) continue;
            auto& visible=state.vehicles.at(i);
            blendFrame(a.body.pose,b.body.pose,t);
            visible.body.pose=a.body.pose;
            for(int j=0;j<b.spec().count;++j) {
                blendFrame(a.wheels[j].pose,b.wheels[j].pose,t);
                visible.wheels[j].pose=a.wheels[j].pose;
            }
        }
        if(seated && state.player.aboard() && infantry::length(destination-eye)<6)
            state.player.passengerEye=eye=infantry::blend(eye,destination,t);
    }
};
}
