// Menu preparation runs the gameplay driver on the visible road once. Only
// rigid transforms and instrument samples survive into presentation.
#pragma once
#include "sequence.hpp"
#include "../../range/vehicle.hpp"
#include <stop_token>

namespace top::range::backdrop {
struct Drive {
    struct Sample { float rpm,brake; int contacts; };
    std::vector<infantry::Frame> poses;
    std::vector<Sample> samples;

    void record(Truck& prop,const Key& spawn,const Path& controls,std::vector<std::array<Vec,3>> triangles,std::stop_token stop) {
        World road{flatTerrain};
        road.roadMesh=std::move(triangles);
        VehiclePhysics fleet;
        fleet.enabled=true;
        auto& v=fleet.truck;
        v=Truck(prop.type,spawn.position,prop.definition,spawn.yaw);
        v.body.pose=v.body.pose.pitch(spawn.pitch);
        v.panels={};
        int ticks=int(std::round(controls.keys.back().time*100));
        poses.reserve((ticks+1)*(1+v.wheels.size()));
        samples.reserve(ticks+1);
        size_t j=0;
        for(int i=0;i<=ticks;++i) {
            if(stop.stop_requested()) return;
            while(j+1<controls.keys.size() && std::round(controls.keys[j+1].time*100)<=i) ++j;
            auto p=controls.keys[j].position;
            DriveInput input{};
            input.ignition=input.parking=i==0;
            input.reverse=p.x<0;
            input.throttle=std::max(0.f,p.x);
            input.steer=p.y;
            input.brake=p.z;
            fleet.step(road,input,{});
            poses.push_back(v.body.pose);
            int contacts=0;
            for(auto& wheel:v.wheels) {
                poses.push_back(wheel.pose);
                contacts+=wheel.contact;
            }
            samples.push_back({v.rpm,input.brake,contacts});
        }
    }
    size_t tick(float t) const {
        return samples.empty()?0:std::min(samples.size()-1,size_t(std::round(std::max(0.f,t)*100)));
    }
    void apply(Truck& v,size_t index) const {
        auto p=poses.begin()+index*(v.wheels.size()+1);
        v.body.pose=*p++;
        for(auto& wheel:v.wheels) wheel.pose=*p++;
        v.rpm=samples[index].rpm;
    }
};
}
