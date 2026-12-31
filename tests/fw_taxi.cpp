// Run a public spectator mission without graphics. Use the actual seated driver,
// mission clock and loaded survey to check braking, lineup, liftoff, gear and climb.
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
        denied(()=>mission.flightControls(1,1.1,0,0,0,0,true));
        denied(()=>mission.flightControls(1,1,0,NaN,0,0,false));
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
        try {mission.finishObservation();return;} catch(e) {}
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
    // Keep the original brake measurements above. Independently establish
    // event order from the vehicle state, without using HUD text as evidence.
    int line=0,power=0,rotate=0,lift=0,unlock=0,stow=0,stable=0;
    int pilot=v.driving.owner;
    auto fuel=v.fuel;
    float maxOffset=0;
    for(int t=2201;t<=13000;++t) {
        Input neutral;
        auto last=v.body.pose.o;
        check(sim.pump(std::chrono::milliseconds(10),neutral),"Departure tick rejected");
        const auto& f=v.body.pose;
        check(v.driving.owner==pilot && !sim.objective().starts_with("FAIL"),"Departure failed");
        check(infantry::length(f.o-last)<3 && v.fuel<=fuel,"Unexpected aircraft or fuel discontinuity");
        fuel=v.fuel;
        auto s=(f.o.x-9600)*.258819045f+(f.o.z-4352)*.965925826f;
        auto r=(f.o.x-9600)*.965925826f-(f.o.z-4352)*.258819045f;
        bool main=v.wheels[0].contact || v.wheels[1].contact;
        bool nose=v.wheels[2].contact;
        if(!line && s<503 && s>497 && v.speed()<.1f && std::abs(r)<1 && infantry::dot(f.z,start.z)>.999f)
            line=t;
        if(line && !lift) maxOffset=std::max(maxOffset,std::abs(r));
        if(line && !power && v.speed()>20 && nose && main) power=t;
        if(power && !rotate && main && !nose && f.z.y>.02f) rotate=t;
        if(!lift && !main && !nose && v.body.velocity.y>0 && f.o.y>start.o.y+.25f) {
            check(rotate && s>-1000 && v.flight.airspeed>65,"Lift before rotation or outside runway");
            lift=t;
        }
        if(v.flight.retraction>0) {
            check(lift && !main && !nose && v.body.velocity.y>0,"Gear unlocked without positive climb");
            if(!unlock)unlock=t;
            if(!stow && v.flight.retraction==1)stow=t;
        }
        if(stow && v.body.velocity.y>20 && f.o.y>start.o.y+120 && std::abs(f.x.y)<.05f &&
           std::abs(v.flight.airspeed-140)<3 && std::abs(infantry::dot(f.x,v.body.spin))<.026f) ++stable;
        else stable=0;
        if(sim.objective().starts_with("PASS   /   STABLE")) break;
    }
    std::cout<<"line "<<line<<" power "<<power<<" rotation "<<rotate<<" lift "<<lift<<" unlock "<<unlock
             <<" stow "<<stow<<" stable "<<stable<<" max cross-track "<<maxOffset<<" "<<sim.objective()<<'\n';
    check(line && line<power && power<rotate && rotate<lift && lift+100<unlock &&
          stow-unlock>=300 && stable>=300 && maxOffset<2 && sim.objective().starts_with("PASS   /   STABLE"),
          "Invalid departure sequence");
    auto end=v.body.pose;
    Input idle;
    for(int i=0;i<20;++i) check(sim.pump(std::chrono::milliseconds(50),idle),"Review rejected");
    check(v.body.pose==end && v.fuel==fuel,"Observation continued after completion");
    Input restart;
    restart.keys=top::range::reset;
    check(sim.pump(std::chrono::milliseconds(10),restart),"Reset rejected");
    Input neutral;
    check(sim.pump(std::chrono::milliseconds(10),neutral) && sim.vehicle() && sim.vehicle()->driving.owner &&
          infantry::length(sim.vehicle()->body.pose.o-start.o)<.5f && sim.objective().find("TAXI")!=std::string::npos,
          "Reset failed to restore the aircraft and pilot");
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
