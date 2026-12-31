// Run a public spectator mission without graphics. Use the actual seated driver,
// mission clock and loaded survey to check steering, wheel travel and pitch.
// Pass the staged core manifest, optional mods folder and qualified mission ID.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include <iostream>
using namespace top::range;
using top::content::check;

// Only the local observer may inspect wheel state. It cannot acquire the
// direct pedal controls reserved for a background presentation.
static void observerAccess() {
    VehiclePhysics fleet;
    fleet.enabled=true;
    MissionInput input{};
    input.fleet=&fleet;
    MissionProgram probe;
    probe.name="observation checks";
    probe.source=R"JS(mission.onStart(()=>{
        function denied(fn) {
            try {fn();} catch(e) {return;}
            throw Error("Unexpected observer access");
        }
        denied(()=>mission.drive(1,0,0));
        denied(()=>mission.vehicleMotion(1,0));
        denied(()=>mission.vehicleMotion(0,255));
        mission.objective("checked");
    }))JS";
    probe.observer=true;
    MissionScript observer;
    observer.advance(probe,input);
    check(observer.objective=="checked","Observer checks did not execute");
    probe.observer=false;
    probe.source=R"JS(mission.onStart(()=>{
        try {mission.camera(1,2,3,0,0);} catch(e) {
            try {mission.vehicleMotion(0,0);} catch(e) {mission.objective("denied");}
        }
    }))JS";
    MissionScript ordinary;
    ordinary.advance(probe,input);
    check(!ordinary.view() && ordinary.objective=="denied","Ordinary mission received observer access");
}

int main(int argc,char** argv) try {
    check(argc==4,"Expected core manifest, mods directory and mission");
    data::Library index(argv[1],argv[2],false,{}, {},true);
    for(auto& issue:index.issues) std::cerr<<issue<<'\n';
    data::Library library(index.catalog,argv[3],false,false);
    auto& mission=library.missions.at(argv[3]);
    mission.install();
    Scene scene(mission.layout,false);
    mission.prepare(scene);
    Simulation sim(scene.world,scene.collision);
    BindingScope scope(sim.definitions());
    check(sim.observingMission() && sim.vehicle(),"Expected local vehicle observer");
    observerAccess();
    auto& v=*sim.vehicle();
    auto start=v.body.pose;
    Player gate{};
    bool atGate=false;
    std::string previous;
    float dip=0,peak=0,minLength=1;
    for(int tick=1;tick<=2200;++tick) {
        Input in;
        check(sim.pump(std::chrono::milliseconds(10),in),"Tick rejected");
        auto displacement=v.body.pose.o-start.o;
        auto pitch=std::asin(v.body.pose.z.y)*180/infantry::pi;
        float distance=infantry::dot(displacement,start.z);
        float lateral=infantry::dot(displacement,start.x);
        if(distance>101) {
            auto camera=sim.observerView();
            if(!atGate) {gate=camera; atGate=true;}
            check(camera.feet==gate.feet && camera.pitch==gate.pitch && camera.yaw==gate.yaw,
                  "The trackside camera moved during braking");
        }
        peak=std::max(peak,v.speed());
        if(distance>95) {
            dip=std::max(dip,-pitch);
            minLength=std::min(minLength,v.wheels.at(2).travel);
        }
        if(tick<=2 || tick%100==0 || previous!=sim.objective()) {
            previous=sim.objective();
            std::cout<<tick<<" xz "<<v.body.pose.o.x<<" "<<v.body.pose.o.z<<" y "<<v.body.pose.o.y
                     <<" driver "<<v.driving.owner<<" m "<<distance<<" side "<<lateral<<" speed "<<v.speed()
                     <<" pitch "<<pitch<<" leg "<<v.wheels.at(2).travel<<" "<<previous<<std::endl;
        }
    }
    std::cout<<"max speed "<<peak<<" dip "<<dip<<" shortest nose leg "<<minLength<<std::endl;
    check(atGate && peak>7 && peak<10 && v.speed()<.1f && dip>.5f && dip<7 && minLength>.09f &&
          std::abs(v.body.pose.z.y)<.01f && v.driving.owner!=0 && sim.objective().starts_with("PASS"),
          "Taxi, brake or suspension recovery failed");
    Input restart;
    restart.keys=top::range::reset;
    check(sim.pump(std::chrono::milliseconds(10),restart),"Reset rejected");
    Input neutral;
    check(sim.pump(std::chrono::milliseconds(10),neutral) && sim.vehicle() && sim.vehicle()->driving.owner &&
          infantry::length(sim.vehicle()->body.pose.o-start.o)<.5f && sim.objective().find("TAXI")!=std::string::npos,
          "Reset failed to restore the aircraft and pilot");
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
