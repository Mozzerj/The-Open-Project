// FW03 ground-handling regression. Load the public observer mission's aircraft
// and fly two independent approaches on a flat Jolt strip. The normal vehicle
// inputs exercise both touchdown loads and abort authority without camera or AI.
#include "../src/range/content.hpp"
#include <iostream>

using namespace top::range;
using top::content::check;

namespace {
float flat(int,int) { return 0; }

void approach(const std::shared_ptr<const VehicleSpec>& spec,bool goAround) {
    World world(Terrain{flat,3000});
    world.roadMesh={{{{-3000,0,-3000},{-3000,0,3000},{3000,0,3000}}},
                    {{{-3000,0,-3000},{3000,0,3000},{3000,0,-3000}}}};
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto& v=fleet.truck;
    v=Truck(VehicleType::direct,{0,1.93f,-1900},spec);
    for(int t=0;t<100;++t) fleet.step(world,{.ignition=!t},{});

    // Keep the gear extended for this isolated pair. Both flights use the
    // same throttle and pitch commands until descending through 15 metres.
    bool inbound=false,decision=false;
    float low=15,firstMain=0,lastClimb=0;
    int loaded=0;
    for(int t=0;t<6000;++t) {
        const auto& f=v.body.pose;
        float y=f.o.y, climb=v.body.velocity.y, air=v.flight.airspeed;
        bool nose=v.wheels[2].contact;
        bool mains=v.wheels[0].contact && v.wheels[1].contact;
        bool contact=nose || v.wheels[0].contact || v.wheels[1].contact;
        check(v.running && v.flight.retraction==0 && std::abs(f.o.x)<10 && f.o.z<2900,
              "Lost power, gear lock or runway alignment");
        if(y>40) inbound=true;
        if(inbound && !decision && y<15) {
            check(climb<-3 && climb>-7 && air>90 && air<105,"Unstable short final");
            decision=true;
        }
        if(inbound && (!decision || goAround)) check(!contact,"Premature touchdown");
        if(decision && goAround) {
            low=std::min(low,y);
            if(y>=60) {
                check(low>7 && climb>15 && air>100,"Go-around missed climb limits");
                std::cout<<"Go-around minimum_m="<<low<<" climb_mps="<<climb<<'\n';
                return;
            }
        }
        if(decision && !goAround && (contact || loaded)) {
            if(!loaded) {
                check(!nose && lastClimb<0 && lastClimb>-2 && air>85,"Nose-first or hard touchdown");
                firstMain=f.o.z;
                std::cout<<"Touchdown speed_mps="<<air<<" sink_mps="<<-lastClimb;
            }
            check(mains && workStats.wheels[0].load>0 && workStats.wheels[1].load>0,
                  "Main gear unloaded during rollout");
            ++loaded;
            if(v.speed()<.1f) {
                float travel=f.o.z-firstMain;
                check(nose && loaded>=300 && travel>200 && travel<1300,"Incomplete landing roll");
                std::cout<<" loaded_ticks="<<loaded<<" roll_m="<<travel<<'\n';
                return;
            }
        }

        DriveInput in;
        in.parking=!t;
        bool reject=decision && goAround;
        in.throttle=reject?1:loaded?0:std::clamp(.17f+.05f*(96-air),0.f,1.f);
        in.brake=loaded && nose?1.f:0.f;
        // A fixed pitch schedule isolates the airframe. Begin the flare
        // at 13 m. Commands depend only on the measured state.
        float target=reject?.27f:!inbound?.17f:y>13?-.005f:.05f;
        float rate=-infantry::dot(f.x,v.body.spin);
        if(air>=85 && !loaded)
            in.elevator=std::clamp(.24f+3.3f*(target-std::asin(f.z.y))-1.25f*rate,-1.f,1.f);
        in.aileron=std::clamp(-2.2f*std::atan2(f.x.y,f.y.y)-.9f*infantry::dot(f.z,v.body.spin),-1.f,1.f);
        lastClimb=climb;
        fleet.step(world,in,{});
    }
    throw std::runtime_error("Approach timed out");
}
}

int main(int argc,char** argv) try {
    check(argc==4,"Expected core manifest, mods directory and mission");
    data::Library index(argv[1],argv[2],false,{}, {},true);
    data::Library library(index.catalog,argv[3],false,false);
    auto spec=library.missions.at(argv[3]).fleet.at(0).config;
    check(spec->wing && spec->count==3,"Expected a fixed-wing study with two mains and nose gear");
    approach(spec,false);
    approach(spec,true);
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
