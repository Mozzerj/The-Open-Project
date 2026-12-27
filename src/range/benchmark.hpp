// windows.cpp and content_parity.cpp use this file to repeat an identical sequence of crew and driving inputs.
// It uses scene.hpp to build the selected terrain, collision geometry and initial objects.
#pragma once
#include "scene.hpp"
#include "simulation.hpp"

namespace top::range {
// Scripted inputs use the normal simulation. Only the test camera and
// the initial position beside the door are set by the fixture.
struct Benchmark {
    const Scene& scene;
    RangeState state;
    int ticks{},driveTicks{};
    explicit Benchmark(const Scene& s):scene(s),state(nullptr,s.world.casualty) { state.initialise(s.world); }

    void step(Input in={}) {
        auto start=profileStart();
        if(!state.tick(scene.world,scene.collision,in)) throw std::runtime_error("Benchmark tick rejected");
        workStats.completedTick(start);
        ++ticks;
        ++workStats.ticks;
    }
    void aim(Vec target) {
        auto& v=state.vehicles.truck;
        auto& p=state.player;
        auto d=v.body.pose.point(target)-p.camera();
        p.yaw=std::atan2(d.x,-d.z);
        p.seatLook=p.yaw-vehicleYaw(v);
        p.pitch=std::atan2(d.y,std::hypot(d.x,d.z));
    }
    void use(Action action) {
        auto hit=state.interactionHit(scene.world,scene.collision);
        auto options=vehicleOptions(state.vehicles.truck,state.objects,state.player,hit);
        if(options.index(action)<0) throw std::runtime_error("Benchmark crew action unavailable");
        Input in;
        in.use={options.target,action,state.inventory.revision};
        step(in);
    }
    void board(int tick) {
        if(!tick) {
            state.player.feet={2.78f,state.soil.ground(2.78f,-166),-165.79f};
            aim({1.33f,.80f,.21f});
            use(Action::swing);
        } else if(tick==53) use(Action::lowerStep);
        else if(tick==106) use(Action::climbIn);
        else if(tick>=205 && tick<350) {
            if(tick==205) aim({.78f,.84f,2});
            step({forward});
        } else if(tick==350) {
            aim({.5f,.58f,2.03f});
            use(Action::drive);
            if(!state.player.seated) throw std::runtime_error("Benchmark driver missing");
        } else step();
    }
    // The release survey starts on a straight road. Hold the mission spawn
    // line with normal steering, independent of the old curved fixture.
    void driveFrame(bool assisted) {
        const float x=scene.world.initialVehicle.body.pose.o.x;
        for(int tick=0;tick<2;++tick)
            drive(assisted,assisted,assisted,[x](float){return x;});
        const auto& v=state.vehicles.truck;
        if(!state.player.seated || v.low!=assisted || v.locked!=(assisted && v.spec().locking) ||
           v.soft!=(assisted && v.spec().inflation))
            throw std::runtime_error("Benchmark driver or drive settings changed");
    }
    template<class Route=float(*)(float)>
    void drive(bool low=true,bool pressure=true,bool lock=true,Route route=finland::track) {
        auto& v=state.vehicles.truck;
        auto p=v.body.pose.o,f=v.body.pose.z;
        Input in;
        if(!driveTicks++) {
            in.drive.range=low;
            in.drive.pressure=pressure;
            in.drive.lock=lock;
        }
        float target=std::atan2(route(p.z+6)-p.x,6.f);
        in.drive.steer=std::clamp(-2*(target-std::atan2(f.x,f.z)),-1.f,1.f);
        in.drive.throttle=v.speed()<6 ? 1.f : .25f;
        step(in);
    }
};
}
