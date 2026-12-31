// Headless rolling check for the common Jolt chassis. Two simple collision
// boxes and a flat slab isolate weight transfer from art, pilot and terrain.
#include "../src/range/world.hpp"
#include <iostream>

using namespace top::range;
namespace {
void require(bool ok,const char* what) {
    if(!ok) throw std::runtime_error(what);
}
float flat(int,int) {return 0;}

VehicleSpec fixture() {
    VehicleSpec s;
    s.thrustN=30000;
    s.authored=true;
    s.dryKg=9700;
    s.dryCentre={0,0,-.55f};
    s.count=3;
    s.pressure=1300;
    s.fuelLitres=300;
    s.suspensionMin=.085f;
    s.suspensionMax=.5f;
    s.sag=.13f;
    s.damping=2;
    s.springMass={3925,3925,2150};
    s.radii={.355f,.355f,.232f};
    s.brakeTorque={8900,8900,0};
    s.parkingTorque={10000,10000,0};
    s.steering={0,0,.6f};
    s.speedAssist=false;
    s.mounts={{1.18f,-1.195f,-1.41f},{-1.18f,-1.195f,-1.41f},{0,-1.318f,2.59f}};
    s.shell={{{0,0,0},{.7f,.55f,6.5f},0},{{0,0,-1.3f},{4.8f,.1f,1.3f},0}};
    s.modules=int(s.shell.size());
    return s;
}

struct Result {
    float speed{},distance{},dip{},compression{},loadGain{},unloading{},settled{};
};

Result run(const World& world,const std::shared_ptr<const VehicleSpec>& spec,float brake) {
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& v=fleet.truck;
    v=Truck(VehicleType::direct,{0,1.92f,0},spec);
    auto step=[&](DriveInput in){fleet.step(world,in,{});};
    for(int i=0;i<300;++i)step({.ignition=!i});
    require(v.running && v.park && v.speed()<.01f,"Engine start or parked support failed");
    for(int i=0;i<600 && v.body.velocity.z<8;++i)step({.throttle=.83f,.parking=!i});
    require(!v.park && v.gear==0 && v.fuel<spec->fuelLitres && v.body.velocity.z>=8,"No free-rolling thrust");
    float z=v.body.pose.o.z, pitch=std::asin(v.body.pose.z.y);
    float nose=v.wheels[2].travel;
    auto load=[](int i){return workStats.wheels[i].load;};
    float front=load(2),rear=load(0)+load(1);
    float base=spec->mounts[2].z-spec->mounts[0].z;
    float supported=v.mass*9.81f*(v.centre.z-spec->mounts[0].z)/base;
    require(std::abs(front-supported)<.04f*supported,"Static load does not match centre of mass");
    Result r;
    r.speed=v.body.velocity.z;
    for(int i=1;i<=700;++i) {
        step({.brake=brake});
        for(auto& wheel:v.wheels)
            require(wheel.contact && wheel.travel>spec->suspensionMin,"Wheel lost contact or bottomed out");
        r.distance=std::max(r.distance,v.body.pose.o.z-z);
        r.dip=std::max(r.dip,pitch-std::asin(v.body.pose.z.y));
        r.compression=std::max(r.compression,nose-v.wheels[2].travel);
        r.loadGain=std::max(r.loadGain,load(2)-front);
        r.unloading=std::max(r.unloading,rear-load(0)-load(1));
        if(i==240 && brake==.35f) {
            // Steady extra nose load = tyre force times CG height / wheelbase.
            // Check during light braking to avoid the grip-limited regime.
            float predicted=2*brake*spec->brakeTorque[0]/spec->wheelRadius(0)*1.92f/base;
            require(std::abs(load(2)-front-predicted)<.2f*predicted,"Inconsistent brake moment");
        }
    }
    r.settled=std::abs(std::asin(v.body.pose.z.y)-pitch);
    require(r.settled<.002f && (brake?v.speed()<.02f:v.speed()>4),"Failed to settle or coast");
    std::cout<<"brake="<<brake<<" speed_mps="<<r.speed<<" travel_m="<<r.distance
             <<" dip_deg="<<r.dip*180/infantry::pi<<" nose_mm="<<r.compression*1000
             <<" added_nose_N="<<r.loadGain<<" unloaded_mains_N="<<r.unloading
             <<" residual_deg="<<r.settled*180/infantry::pi<<'\n';
    return r;
}
}

int main() {
    World world(Terrain{flat,256});
    world.roadMesh={{{{-256,0,-256},{-256,0,256},{256,0,256}}},
                    {{{-256,0,-256},{256,0,256},{256,0,-256}}}};
    auto spec=std::make_shared<const VehicleSpec>(fixture());
    auto coast=run(world,spec,0),light=run(world,spec,.35f),firm=run(world,spec,1);
    require(coast.speed==light.speed && light.speed==firm.speed,"Mismatched rolling speeds");
    require(coast.distance>light.distance && light.distance>firm.distance && firm.distance>3,"Stopping distance order");
    require(coast.dip<.002f && light.dip>.01f && firm.dip>light.dip,"Nose dip order");
    require(light.compression>.02f && firm.compression>light.compression,"Nose strut travel");
    require(light.loadGain>5000 && firm.loadGain>light.loadGain && firm.unloading>light.unloading,"Load transfer");
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& v=fleet.truck;
    v=Truck(VehicleType::direct,{0,1.92f,0},spec);
    for(int i=0;i<200;++i)fleet.step(world,{.throttle=1,.parking=!i},{});
    require(!v.running && v.speed()<.02f,"Unpowered wheels drove the chassis");
    for(int i=0;i<250;++i)fleet.step(world,{.throttle=.7f,.steer=.4f,.ignition=!i},{});
    require(v.speed()>3 && v.body.pose.z.x<-.1f,"Nose gear steering failed");
    v.fuel=0;
    fleet.step(world,{.throttle=1},{});
    require(!v.running && v.rpm==0 && workStats.throttle==0,"Thrust persisted after fuel loss");
}
