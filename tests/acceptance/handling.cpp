// Compare ground handling at fixed controls, including active save and replay.
// Scene supplies identical road geometry, vehicle definitions and input for each adapter.
#include "../../src/range/scene.hpp"
#include "../../src/range/fleet_probe.hpp"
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
        DriveInput in=i<50 ? DriveInput{.throttle=.55f,.steer=.1f} : DriveInput{.brake=1};
        source.step(world,in,{});
        copy.step(world,in,{});
        if(!(source==copy)) throw std::runtime_error("Moving restore diverged");
    }
    if(source.suspensionState()!=copy.suspensionState()) throw std::runtime_error("Suspension replay");
    {
        VehiclePhysics bad;
        bad.enabled=true;
        bad.truck=copy.truck;
        bad.prepare(world);
        saved.pop_back();
        try { bad.restoreSuspension(saved); }
        catch(const std::runtime_error&) {return;}
        throw std::runtime_error("Truncated suspension state accepted");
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
    while(truck.speed()<6 && ticks<1500) {step({.throttle=.85f});++ticks;}
    if(ticks==1500) throw std::runtime_error("Acceleration");
    auto begin=truck.body.pose.o;
    for(int i=0;i<500 && truck.speed()>.1f;++i) step({.brake=1});
    if(truck.speed()>.1f) throw std::runtime_error("Braking");
    float stop=infantry::length(truck.body.pose.o-begin);
    for(int i=0;i<400;++i) step({.throttle=truck.speed()<4?.65f:0.f,.steer=.65f});
    float distance=0,angle=0;
    for(int i=0;i<300;++i) {
        step({.throttle=truck.speed()<4?.65f:0.f,.steer=.65f});
        distance+=truck.speed()*.01f;
        angle+=std::abs(truck.body.spin.y)*.01f;
    }
    if(angle<.1f) throw std::runtime_error("Turn");
    std::cout<<truck.spec().count<<" "<<mode<<" "<<ticks<<" "<<stop<<" "<<distance/angle<<std::endl;
    checkReplay(world,fleet);
}

static void changeDirection(const World& world,VehicleType type) {
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& v=fleet.truck;
    v=Truck(type,{0,type==VehicleType::walk?1.033f:.89f,-40});
    auto step=[&](DriveInput in){fleet.step(world,in,{});};
    step(start());
    DriveInput back{};
    back.reverse=true;
    for(int i=0;i<300 && v.speed()<2;++i) step(back);
    if(v.gear!=-1 || infantry::dot(v.body.velocity,v.body.pose.z)>-1)
        throw std::runtime_error("Reverse drive");
    step({});
    if(v.gear) throw std::runtime_error("Reverse clutch stayed engaged");
    step(back);
    step({.throttle=1});
    if(v.gear || v.direction!=-1) throw std::runtime_error("Unsafe direction change");
    for(int i=0;i<200 && v.speed()>.25f;++i) step({.throttle=1});
    step({.throttle=1});
    if(v.direction!=1) throw std::runtime_error("Forward shift delayed after stop");
    for(int i=0;i<10;++i) step({.throttle=1});
    step({});
    if(v.gear) throw std::runtime_error("First gear drove after release");
    for(int i=0;i<300;++i) step({});
    if(v.speed()>.1f) throw std::runtime_error("Powered creep on level ground");
    for(int i=0;i<200;++i) step({.throttle=1});
    if(infantry::dot(v.body.velocity,v.body.pose.z)<1) throw std::runtime_error("Forward drive");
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
    parked.step(world,start(),{});
    for(int i=0;i<300;++i) parked.step(world,{},{});
    if(parked.truck.body.pose.o.z>=at.z-.1f) throw std::runtime_error("Coasting blocked on slope");
    for(auto& tri:world.roadMesh) for(auto& p:tri) {
        p.y=0;
        if(p.z>0) p.z=0;
    }
    VehiclePhysics edge;
    edge.enabled=true;
    edge.truck=Truck(VehicleType::direct,{0,.89f,-8});
    edge.step(world,start(),{});
    for(int i=0;i<450 && edge.truck.body.pose.o.y>-2;++i) edge.step(world,{.throttle=.9f},{});
    if(!(edge.truck.body.pose.o.y<=-2)) throw std::runtime_error("False support beyond edge");
}

static void movingSupport() {
    Scene scene(Scene::Layout::flat,false);
    for(int test=0;test<4;++test) {
        VehiclePhysics fleet;
        fleet.enabled=true;
        fleet.truck=Truck(VehicleType::direct,{0,test==0?1.89f:.89f,0});
        for(int i=0;i<460;++i) {
            DriveInput control=i==0 || (test==0 && i==1) ? start() : DriveInput{};
            if(test && i<250) control.throttle=.55f;
            auto centre=[&](int t) {
                if(test==0) return Vec{0,.8f,std::max(0,t-120)*.005f};
                if(test==1) return Vec{0,-.18f,9.f+.001f*t};
                return Vec{(t-165)*(test==2?.019f:.04f),test==2?.9f:.25f,3.f};
            };
            MovingSupport deck{centre(i),test<2?Vec{5,.2f,5}:test==2?Vec{.3f,.9f,.3f}:Vec{.25f,.25f,.25f},centre(i+1)};
            fleet.advance(scene.world,{&control,1},{},{&deck,1});
            if(!std::isfinite(fleet.truck.speed())) throw std::runtime_error("Moving obstacle instability");
        }
        auto at=fleet.truck.body.pose.o;
        if(test==0 && (at.z<1 || at.y<1.3f)) throw std::runtime_error("Lost moving support");
        if(test==1 && at.z<5) throw std::runtime_error("Failed to enter moving deck");
    }
}

int main() try {
    Scene scene(Scene::Layout::flat,false);
    for(auto type:{VehicleType::direct,VehicleType::walk})
        for(int mode:{0,1,2}) drive(scene.world,type,mode);
    VehiclePhysics parked;
    parked.enabled=true;
    DriveInput idle{};
    idle.ignition=idle.shift=true;
    parked.step(scene.world,idle,{});
    double fuel=parked.truck.fuel;
    float heat=parked.truck.temperatureC;
    for(int i=0;i<600;++i) parked.step(scene.world,{},{});
    // Looking around must not wake or move an idling chassis.
    auto pose=parked.truck.body.pose;
    fleetProbe={};
    DriveInput view{};
    view.camera=true;
    for(int i=0;i<20;++i) parked.step(scene.world,view,{});
    if(fleetProbe.casts && fleetProbe.casts!=20*parked.truck.wheels.size())
        throw std::runtime_error("Sleeping suspension should cast once per wheel per tick");
    if(parked.truck.body.pose!=pose) throw std::runtime_error("Camera disturbed parked vehicle");
    if(parked.truck.direction || parked.truck.speed()>.01f || parked.truck.fuel>=fuel ||
       parked.truck.temperatureC<=heat || parked.truck.rpm!=parked.truck.spec().idleRpm)
        throw std::runtime_error("Stationary power");
    DriveInput go{};
    go.parking=true;
    parked.step(scene.world,go,{});
    for(int i=0;i<200;++i) parked.step(scene.world,{.throttle=1},{});
    if(parked.truck.speed()<1) throw std::runtime_error("Neutral wake");
    for(auto type:{VehicleType::direct,VehicleType::walk}) changeDirection(scene.world,type);
    support();
    movingSupport();
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
