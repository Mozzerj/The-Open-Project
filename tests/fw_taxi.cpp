// Run a public spectator mission without graphics. Use the actual seated driver,
// mission clock and loaded survey through the circuit and touch-and-go checks.
// Pass the staged manifest, mods directory and mission. Append intact or loss
// to check the corresponding FW05 continuation and its Reset behaviour.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include "../src/range/map_height.hpp"
#include <iostream>
using namespace top::range;
using top::content::check;

// Only the local observer may inspect wheel state. It cannot acquire the
// direct pedal controls reserved for a background presentation.
static void observerAccess(const Truck& aircraft) {
    VehiclePhysics fleet;
    fleet.enabled=true;
    fleet.truck=aircraft;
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
        denied(()=>mission.separatePart(1,"flaperon_left"));
        denied(()=>mission.separatePart(0,"unknown"));
        denied(()=>mission.separatePart(0,"lifting_left"));
        mission.separatePart(0,"flaperon_left");
        denied(()=>mission.separatePart(0,"stabilator_right"));
        mission.objective("checked");
    }))JS";
    probe.observer=true;
    MissionScript observer;
    observer.advance(probe,input);
    check(observer.objective=="checked","Observer checks did not execute");
    check(observer.separateVehicle==0 &&
          observer.separateSection==aircraft.spec().damage.index("flaperon_left") &&
          fleet.truck.loose.empty(),"Separation must queue until the simulation commits the tick");
    probe.source=R"JS(mission.onStart(()=>{
        try {mission.separatePart(0,"flaperon_left");} catch(e) {mission.objective("denied");}
    }))JS";
    probe.observer=false;
    for(bool background:{false,true}) {
        PresentationInput camera{};
        input.presentation=background?&camera:nullptr;
        MissionScript blocked;
        blocked.advance(probe,input);
        check(blocked.separateVehicle<0 && blocked.objective=="denied","Unprivileged section release");
    }
    input.presentation=nullptr;
    probe.observer=true;
    fleet.truck.separate(observer.separateSection);
    MissionScript duplicate;
    duplicate.advance(probe,input);
    check(duplicate.separateVehicle<0 && duplicate.objective=="denied","Detached section released twice");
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

// Check the route independently of the pilot's lookahead and cached clearance.
// Fjell has no live road wear. Both height probes use its original survey.
static void circuit(Simulation& sim,const World& world,int departure) {
    const auto& v=*sim.vehicle();
    const int pilot=v.driving.owner;
    const float radius=std::hypot(v.spec().halfWidth,v.spec().halfLength)+2;
    auto fuel=v.fuel;
    auto camera=sim.observerView().feet;
    Vec passStart{};
    int gate=0,fixed=0,longest=0,inBand=0;
    float passDistance=0,minHeight=1e6f,maxHeight=0,margin=1e6f;
    float slow=1e6f,fast=0,left=0,right=0;
    double length=0;
    for(int t=departure+1;t<=departure+17000;++t) {
        Input neutral;
        auto last=v.body.pose.o;
        check(sim.pump(std::chrono::milliseconds(10),neutral),"Circuit tick rejected");
        const auto& f=v.body.pose;
        const auto& text=sim.objective();
        check(v.driving.owner==pilot && v.running && v.fuel>0 && v.fuel<=fuel,"Lost pilot, power or fuel continuity");
        fuel=v.fuel;
        check(v.flight.retraction==1 && !v.wheels[0].contact && !v.wheels[1].contact && !v.wheels[2].contact,
              "Gear movement or wheel contact on circuit");
        float step=infantry::length(f.o-last);
        check(step>1 && step<3,"Unexpected aircraft displacement");
        length+=step;
        float bank=std::atan2(f.x.y,f.y.y);
        check(std::abs(bank)<1.2f && v.flight.airspeed>=126 && v.flight.airspeed<=224,
              "Outside route bank or speed limits");
        left=std::min(left,bank);
        right=std::max(right,bank);
        slow=std::min(slow,v.flight.airspeed);
        fast=std::max(fast,v.flight.airspeed);
        float agl=f.o.y-mapHeight(world,nullptr,f.o.x,f.o.z,0);
        inBand+=agl>=100 && agl<=200;
        minHeight=std::min(minHeight,agl);
        maxHeight=std::max(maxHeight,agl);
        // The midpoint square includes the full footprint at both ends.
        auto mid=(last+f.o)*.5f;
        float high=mapHeight(world,nullptr,mid.x,mid.z,radius+step*.5f);
        float gap=std::min(last.y,f.o.y)-radius-high;
        check(gap>=55,"Aircraft crossed the clearance floor");
        margin=std::min(margin,gap);

        // The camera observes the pose before this tick's physics solve.
        // It should pan with the jet from one stationary mountainside point.
        auto eye=sim.observerView();
        if(eye.feet==camera) {
            if(!fixed) passStart=last;
            ++fixed;
            check((gate==9 || gate==10) && infantry::dot(eye.look(),infantry::unit(last-camera))>.999f,
                  "Fixed camera outside saddle pass or off target");
            if(fixed>longest) {
                longest=fixed;
                passDistance=infantry::length(last-passStart);
            }
        } else fixed=0;
        camera=eye.feet;

        if(text.starts_with("PASS   /   MOUNTAIN CIRCUIT")) {
            check(gate==16 && f.o.z>3450 && f.o.x<0 && f.z.z>.9f,"Missed return valley");
            check(longest>=350 && passDistance>550 && fixed==0,"Missing fixed pass or chase return");
            check(left<-.7f && right>.1f && length>19000,"Missing circuit manoeuvres");
            std::cout<<"Circuit tick "<<t<<" gates "<<gate<<" path_m "<<length
                     <<" air_mps "<<slow<<".."<<fast<<" bank_deg "<<left*180/infantry::pi
                     <<".."<<right*180/infantry::pi<<" agl_m "<<minHeight<<".."<<maxHeight
                     <<" ticks_100_200m "<<inBand<<"/"<<(t-departure)<<" percent "<<100.*inBand/(t-departure)
                     <<" sweep_margin_m "<<margin<<" fixed_s "<<longest*.01<<" pass_m "<<passDistance
                     <<"\n"<<text<<'\n';
            return;
        }
        check(text.starts_with("GATE "),"Unexpected circuit status: "+text);
        int next=std::stoi(text.substr(5));
        check((gate && next==gate) || (next==gate+1 && next<=16),"Skipped or reordered route gate");
        if(next!=gate) {
            gate=next;
            std::cout<<t<<" "<<text.substr(0,text.find('\n'))<<'\n';
        }
    }
    throw std::runtime_error("Circuit did not finish");
}

// Independently check the physical sequence on Fjell's 2,000 x 40 m strip.
// Wheel contact alone can include a rebounding, fully extended suspension.
// Use the single vehicle's measured Jolt loads to prove a continuous roll.
static void touchAndGo(Simulation& sim) {
    const auto& v=*sim.vehicle();
    const int pilot=v.driving.owner;
    auto fuel=v.fuel;
    int extend=0,locked=0,touch=0,lift=0,retract=0,stow=0,steady=0;
    int loaded=0,longest=0;
    float first=0,roll=0,slow=1e6f,gain=0,offset=0;
    for(int t=1;t<=45000;++t) {
        auto last=v.body.pose.o;
        float climb=v.body.velocity.y;
        Input neutral;
        check(sim.pump(std::chrono::milliseconds(10),neutral),"Return tick rejected");
        const auto& f=v.body.pose;
        const auto& text=sim.objective();
        if(text.starts_with("FAIL")) throw std::runtime_error(text);
        check(v.driving.owner==pilot && v.running && v.fuel>0 && v.fuel<=fuel &&
              infantry::length(f.o-last)<3,"Aircraft or pilot discontinuity on return");
        fuel=v.fuel;
        float gear=v.flight.retraction;
        if(!extend && gear<1) extend=t;
        if(!locked && gear==0) locked=t;
        if(locked && !lift) check(gear==0,"Gear unlocked before liftoff");
        bool main=v.wheels[0].contact || v.wheels[1].contact;
        bool nose=v.wheels[2].contact;
        if(main || nose) {
            check(!lift && main,"Bounce or nose-only contact");
            float s=(f.o.x-9600)*.258819045f+(f.o.z-4352)*.965925826f;
            float r=(f.o.x-9600)*.965925826f-(f.o.z-4352)*.258819045f;
            offset=std::max(offset,std::abs(r));
            check(std::abs(s)<1000 && offset+v.spec().halfWidth<20 &&
                  f.z.x*.258819045f+f.z.z*.965925826f<-.98f,"Outside northbound runway");
            if(!touch) {
                check(extend && locked-extend>=300 && locked<t && !nose && climb<0 && climb>-5,
                      "Missing gear lock, nose-first or hard touchdown");
                touch=t;
                std::cout<<"Touchdown s "<<s<<" offset_m "<<r<<" sink_mps "<<-climb
                         <<" air_mps "<<v.flight.airspeed<<'\n';
            }
            slow=std::min(slow,v.flight.airspeed);
            gain=std::max(gain,v.flight.airspeed-slow);
            if(workStats.wheels.at(0).load>0 && workStats.wheels.at(1).load>0) {
                if(!loaded) first=s;
                if(++loaded>longest) {
                    longest=loaded;
                    roll=first-s;
                }
            } else loaded=0;
        } else if(touch && !lift) {
            check(longest>=100 && roll>=80 && gain>1 && v.body.velocity.y>0,
                  "No sustained loaded roll, acceleration or positive liftoff");
            lift=t;
        }
        if(lift && !stow) {
            check(v.body.velocity.y>0,"Lost climb during second departure");
            if(!retract && gear>0) retract=t;
            if(gear==1) stow=t;
        }
        if(stow && f.o.y>182 && v.body.velocity.y>10 && v.flight.airspeed>100 && gear==1 &&
           std::abs(f.x.y)<.09f && std::abs(infantry::dot(f.x,v.body.spin))<.05f) ++steady;
        else steady=0;
        if(text.starts_with("PASS   /   TOUCH AND GO")) {
            check(lift && retract-lift>=100 && stow-retract>=300 && steady>=100,
                  "Missing sustained climb, second gear cycle or stable departure");
            std::cout<<"Return ticks "<<t<<" locked "<<locked<<" touch "<<touch
                     <<" loaded_ticks "<<longest<<" roll_m "<<roll<<" gain_mps "<<gain
                     <<" max_offset_m "<<offset<<" lift "<<lift<<" retract "<<retract
                     <<" stow "<<stow<<" steady "<<steady<<'\n'<<text<<'\n';
            return;
        }
    }
    throw std::runtime_error("Touch-and-go did not finish");
}

// Check the final physical state independently of the public pilot's HUD.
// A comparison run must fly the whole preceding mission in the same seat.
static void recovery(Simulation& sim,bool damaged) {
    const auto& v=*sim.vehicle();
    const auto& zones=v.spec().damage.zones;
    const int pilot=v.driving.owner;
    int first=0,second=0,steady=0;
    float peak=0;
    bool abort=false;
    check(v.loose.empty(),"Control loss before the second climb");
    for(int t=1;t<=3600;++t) {
        Input neutral{};
        check(sim.pump(std::chrono::milliseconds(10),neutral),"Recovery tick rejected");
        const auto& f=v.body.pose;
        const auto& text=sim.objective();
        check(v.driving.owner==pilot && v.running && v.flight.retraction==1 &&
              !text.starts_with("FAIL"),"Interrupted recovery");
        check(v.loose.size()<=(damaged?2u:0u),"Unexpected separation");
        if(!v.loose.empty() && !first) {
            check(steady>=149 && zones[v.loose[0].root].id=="flaperon_left","Wrong first release or unsteady entry");
            first=t;
        }
        if(v.loose.size()==2 && !second) {
            check(t-first==600 && zones[v.loose[1].root].id=="stabilator_right","Wrong opposite release");
            second=t;
        }
        float bank=std::atan2(f.x.y,f.y.y);
        if(first && t-first<200) peak=std::max(peak,std::abs(bank));
        bool level=std::abs(bank)<.025f && std::abs(infantry::dot(f.z,v.body.spin))<.018f &&
                   std::abs(infantry::dot(f.x,v.body.spin))<.015f && std::abs(v.body.velocity.y)<2 &&
                   std::abs(v.flight.airspeed-145)<3;
        steady=level?steady+1:0;
        abort|=text.find("RECOVER")!=std::string::npos;
        if(!text.starts_with("RESULT")) continue;
        check(text.find("STABLE")!=std::string::npos && steady>=200 && abort==damaged,
              "Pilot decision or measured stability mismatch");
        if(damaged)
            check(first && second && peak>.01f && std::abs(v.flight.aileron)>.08f &&
                  text.find("Return advised")!=std::string::npos,"Missing response to control loss");
        else check(std::abs(v.flight.aileron)<.01f && text.find("Holding course")!=std::string::npos,
                   "Unnecessary correction on intact airframe");
        std::cout<<"Comparison ticks "<<t<<" release ticks "<<first<<" "<<second
                 <<" steady "<<steady<<" roll control "<<v.flight.aileron<<'\n'<<text<<'\n';
        return;
    }
    throw std::runtime_error("Recovery did not finish");
}

int main(int argc,char** argv) try {
    check(argc==4 || (argc==5 && (std::string_view(argv[4])=="intact" || std::string_view(argv[4])=="loss")),
          "Expected core manifest, mods directory, mission and optional intact or loss");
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
    observerAccess(*sim.vehicle());
    auto& v=*sim.vehicle();
    auto start=v.body.pose;
    auto initialFuel=v.fuel;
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
    int departure=0;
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
        if(sim.objective().starts_with("PASS   /   STABLE")) {departure=t;break;}
    }
    std::cout<<"line "<<line<<" power "<<power<<" rotation "<<rotate<<" lift "<<lift<<" unlock "<<unlock
             <<" stow "<<stow<<" stable "<<stable<<" max cross-track "<<maxOffset<<" "<<sim.objective()<<'\n';
    check(line && line<power && power<rotate && rotate<lift && lift+100<unlock &&
          stow-unlock>=300 && stable>=300 && maxOffset<2 && sim.objective().starts_with("PASS   /   STABLE"),
          "Invalid departure sequence");
    circuit(sim,scene.world,departure);
    touchAndGo(sim);
    if(argc==5) recovery(sim,std::string_view(argv[4])=="loss");
    fuel=v.fuel;
    auto end=v.body.pose;
    Input idle;
    for(int i=0;i<20;++i) check(sim.pump(std::chrono::milliseconds(50),idle),"Review rejected");
    check(v.body.pose==end && v.fuel==fuel,"Observation continued after completion");
    Input restart;
    restart.keys=top::range::reset;
    check(sim.pump(std::chrono::milliseconds(10),restart),"Reset rejected");
    Input neutral;
    check(sim.pump(std::chrono::milliseconds(10),neutral) && sim.vehicle() && sim.vehicle()->driving.owner==pilot &&
          sim.vehicle()->loose.empty() && sim.vehicle()->flight.retraction==0 && std::abs(sim.vehicle()->fuel-initialFuel)<.02 &&
          infantry::length(sim.vehicle()->body.pose.o-start.o)<.5f && sim.objective().find("TAXI")!=std::string::npos,
          "Reset failed to restore the aircraft and pilot");
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
