// Menu preparation runs the gameplay driver on the visible road once. Only
// rigid transforms and instrument samples survive into presentation.
#pragma once
#include "sequence.hpp"
#include "../../range/vehicle.hpp"
#include <stop_token>
#include <chrono>

namespace top::range::backdrop {
struct Drive {
    struct Sample { float rpm,brake; int contacts; };
    std::vector<infantry::Frame> poses;
    std::vector<Sample> samples;

    void record(const World& road,int ticks,Path& camera,std::stop_token stop) {
        content::check(bool(road.script),"Background mission needs a script");
        MissionScript script;
        PresentationInput controls{};
        controls.mounted=road.vehicles;
        VehiclePhysics fleet;
        fleet.enabled=road.vehicles;
        auto& v=fleet.truck;
        if(road.vehicles) {
            v=road.initialVehicle;
            v.panels={};
            poses.reserve((ticks+1)*(1+v.wheels.size()));
            samples.reserve(ticks+1);
        }
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        for(int i=0;i<=ticks;++i) {
            if((i&31)==0 && std::chrono::steady_clock::now()>deadline)
                throw std::runtime_error("Background mission exceeded preparation budget");
            if(stop.stop_requested()) return;
            auto p=road.vehicles?v.body.pose.o:road.start;
            script.advance(*road.script,{double(i),p.x,p.y,p.z,0,road.vehicles?v.host:0,
                                         road.vehicles?&fleet:nullptr,nullptr,&controls});
            content::check(!script.commands && script.routes.empty(),"Background mission cannot issue gameplay orders");
            if(controls.cameraChanged) {
                camera.keys.push_back({i*.01f,{controls.x,controls.y,controls.z},controls.yaw,controls.pitch});
                controls.cameraChanged=false;
            }
            if(!i) content::check(!camera.keys.empty(),"Call mission.camera on start");
            if(!road.vehicles) continue;
            DriveInput input{};
            input.ignition=input.parking=i==0;
            input.reverse=controls.throttle<0;
            input.throttle=std::max(0.f,controls.throttle);
            input.steer=controls.steer;
            input.brake=controls.brake;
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
