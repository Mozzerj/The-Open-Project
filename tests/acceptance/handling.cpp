// Compare ground handling at fixed controls, including active save and replay.
// Scene supplies identical road geometry, vehicle definitions and input for each adapter.
#include "../../src/range/scene.hpp"
#include <iostream>
using namespace top::range;

static DriveInput start() {
    DriveInput in{};
    in.ignition=in.parking=true;
    return in;
}

static void checkReplay(const World& world,VehiclePhysics& source) {
    auto saved=source.suspensionState();
    VehiclePhysics copy;
    copy.enabled=true;
    copy.truck=source.truck;
    copy.prepare(world);
    copy.restoreSuspension(saved);
    for(int i=0;i<100;++i) {
        DriveInput in=i<50 ? DriveInput{.55f,.1f} : DriveInput{0,0,1};
        source.step(world,in,{});
        copy.step(world,in,{});
        if(!(source==copy)) throw std::runtime_error("Moving restore diverged");
    }
    if(source.suspensionState()!=copy.suspensionState()) throw std::runtime_error("Suspension replay");
    if(*vehicleModel()) {
        VehiclePhysics bad;
        bad.enabled=true;
        bad.truck=copy.truck;
        bad.prepare(world);
        saved[0]^=1;
        try { bad.restoreSuspension(saved); }
        catch(const std::runtime_error&) {return;}
        throw std::runtime_error("Mismatched model accepted");
    }
}

static void drive(const World& world,VehicleType type,int mode) {
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& truck=fleet.truck;
    truck=Truck(type,{0,type==VehicleType::walk?1.033f:.89f,-70});
    if(mode==1) truck.weigh({},500);
    if(mode==2) truck.condition[3]=0;
    auto step=[&](DriveInput in) {
        fleet.step(world,in,{});
        if(!std::isfinite(truck.speed()) || truck.body.pose.y.y<.6f)
            throw std::runtime_error("Unstable chassis");
    };
    step(start());
    int ticks=0;
    while(truck.speed()<6 && ticks<1500) {step({.85f});++ticks;}
    if(ticks==1500) throw std::runtime_error("Acceleration");
    auto begin=truck.body.pose.o;
    for(int i=0;i<500 && truck.speed()>.1f;++i) step({0,0,1});
    if(truck.speed()>.1f) throw std::runtime_error("Braking");
    float stop=infantry::length(truck.body.pose.o-begin);
    for(int i=0;i<400;++i) step({truck.speed()<4?.65f:0.f,.65f});
    float distance=0,angle=0;
    for(int i=0;i<300;++i) {
        step({truck.speed()<4?.65f:0.f,.65f});
        distance+=truck.speed()*.01f;
        angle+=std::abs(truck.body.spin.y)*.01f;
    }
    if(angle<.1f) throw std::runtime_error("Turn");
    std::cout<<truck.spec().count<<" "<<mode<<" "<<ticks<<" "<<stop<<" "<<distance/angle<<std::endl;
    checkReplay(world,fleet);
}

static void support() {
    Scene scene(Scene::Layout::flat,false);
    auto& world=scene.world;
    // A continuous slope must hold a parked vehicle. Removing the far half
    // of the road must let the same vehicle fall even above visual terrain.
    for(auto& tri:world.roadMesh) for(auto& p:tri) p.y=p.z*.04f;
    VehiclePhysics parked;
    parked.enabled=true;
    parked.truck=Truck(VehicleType::direct,{0,.89f,0});
    parked.step(world,start(),{});
    parked.step(world,start(),{});
    for(int i=0;i<600;++i) parked.step(world,{},{});
    auto at=parked.truck.body.pose.o;
    for(int i=0;i<300;++i) parked.step(world,{},{});
    if(infantry::length(parked.truck.body.pose.o-at)>.02f) throw std::runtime_error("Slope creep");
    for(auto& tri:world.roadMesh) for(auto& p:tri) {
        p.y=0;
        if(p.z>0) p.z=0;
    }
    VehiclePhysics edge;
    edge.enabled=true;
    edge.truck=Truck(VehicleType::direct,{0,.89f,-8});
    edge.step(world,start(),{});
    for(int i=0;i<450 && edge.truck.body.pose.o.y>-2;++i) edge.step(world,{.9f},{});
    if(!(edge.truck.body.pose.o.y<=-2)) throw std::runtime_error("False support beyond edge");
}

int main() try {
    Scene scene(Scene::Layout::flat,false);
    for(auto type:{VehicleType::direct,VehicleType::walk})
        for(int mode:{0,1,2}) drive(scene.world,type,mode);
    support();
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
