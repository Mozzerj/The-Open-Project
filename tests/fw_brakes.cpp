// Headless rolling check for the common Jolt chassis. Two simple collision
// boxes and a flat slab isolate weight transfer from art, pilot and terrain.
#include "../src/range/world.hpp"
#include "../src/range/fleet_probe.hpp"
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

// One lifting surface through the mass centre and a temporary headwind
// give the rig real clearance without a long runway or scripted poses.
void gearCycle(World& world) {
    auto spec=std::make_shared<VehicleSpec>(fixture());
    auto wing=std::make_shared<FixedWing>();
    wing->gearSeconds=.2f;
    wing->legs.resize(3);
    for(int i=0;i<3;++i) {
        wing->legs[i].pivot=spec->mounts[i];
        wing->legs[i].pitch=infantry::pi*.5f;
    }
    spec->wing=wing;
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& v=fleet.truck;
    v=Truck(VehicleType::direct,{0,1.92f,0},spec);
    wing->surfaces={{v.centre,30,5,.18f,.3f,0,0,0,0,false,{}}};
    auto& travel=v.flight.retraction;
    auto contact=[&]{return std::count_if(v.wheels.begin(),v.wheels.end(),[](auto& w){return w.contact;});};
    auto step=[&](bool up){
        bool loaded=contact()>0;
        auto casts=fleetProbe.casts;
        fleet.step(world,{.gearUp=up},{});
        if(loaded)require(travel==0,"Gear unlocked under load");
        if(travel>0) {
            require(!contact(),"Unlocked gear carried load");
            // Only the fleet profiling build counts suspension rays.
            require(fleetProbe.casts==casts,"Unlocked gear cast a suspension ray");
        }
    };
    fleet.step(world,{.parking=true},{});
    for(int i=0;i<150;++i)step(true);
    require(travel==0 && contact()==3,"Missing ground support");
    world.breeze={0,0,-110};
    for(int i=0;i<100 && travel==0;++i)step(true);
    require(travel>0 && travel<.1f && !contact() && v.body.velocity.y>0,"Failed airborne unlock");
    for(int i=0;i<20;++i)step(true);
    require(travel==1 && v.wheelFrame(2).o.y-v.wheels[2].pose.o.y>.4f,"Leg did not fold");
    world.breeze={};
    for(int i=0;i<150 && (v.body.velocity.y>=0 || v.body.pose.o.y>2.6f);++i)step(true);
    require(travel==1 && !contact(),"Gear extended in descent");
    bool overlap=false;
    for(int i=0;i<22 && travel>0;++i) {
        step(false);
        if(travel>0 && v.body.pose.o.y<2.f)overlap=true;
    }
    require(overlap && travel==0,"No gear stroke across ground level");
    for(int i=0;i<300;++i)step(false);
    require(contact()==3 && std::abs(v.body.pose.o.y-1.92f)<.04f,"Extended gear failed to support chassis");
}
// A cell that was far below the fuselage must become solid on descent
// even if neither the aircraft nor the camera crosses a tile boundary.
void streamedDescent(bool raised) {
    Landmarks scenery;
    if(raised) scenery.add({{{623,0,15},{657,26,49}},Form::hangar,0});
    World world(Terrain{flat,1024,nullptr,0,0,true,&scenery});
    world.roadMesh={{{{-1,0,-1},{-1,0,1},{1,0,1}}}}; // Pinned origin, well outside the test.
    auto spec=std::make_shared<VehicleSpec>(fixture());
    auto wing=std::make_shared<FixedWing>();
    wing->gearSeconds=.5f;
    wing->legs.resize(3);
    spec->wing=wing;
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& v=fleet.truck;
    v=Truck(VehicleType::direct,{640,160,32},spec);
    v.flight.retraction=1;
    float floor=raised?26.f:0.f;
    bool near=false;
    for(int tick=0;tick<900;++tick) {
        fleet.step(world,{.parking=!tick,.gearUp=true},{});
        require(v.body.pose.o.y>floor-.1f,"Missed terrain or roof after high flight");
        near|=v.body.pose.o.y<floor+2;
    }
    require(near,"Descent did not exercise streamed collision");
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
    v.fuel=100;
    fleet.step(world,{.throttle=1,.ignition=true},{});
    require(v.running && workStats.throttle>0,"No power after restart");
    v.condition[1]=0;
    fleet.step(world,{.throttle=1},{});
    require(!v.running && v.rpm==0 && workStats.throttle==0,"Thrust persisted after engine loss");
    gearCycle(world);
    streamedDescent(false);
    streamedDescent(true);
}
