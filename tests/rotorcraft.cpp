// Test the shared package compiler and the real Jolt fleet. A staged build
// also exercises the selected rescue airfield. Pass flight or bothnia.training
// for the cockpit checks and append response to check every incident site.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include "../src/range/rotorcraft.hpp"
#include "../src/range/instruments.hpp"
#include "../src/range/vehicle_view.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace top::range;
int main(int argc,char** argv){
    const std::string mission=argc==1?"core.grid":std::string_view(argv[1])=="flight"?"bothnia.flight":argv[1];
    data::Library lib("assets/package.json",{},argc>1,{},mission);
    auto& m=lib.missions.at(mission);
    m.install();
    Scene scene(m.layout,argc>1);m.prepare(scene);
    auto& w=scene.world;
    if(argc>2){
        // Short ground fixtures use the map heights, doors, crew commands,
        // gear and medical ticks. Co-locate handover to isolate each approach.
        assert(w.response && w.response->sites.size()>=2);
        namespace fs=std::filesystem;
        auto root=fs::temp_directory_path()/("dispatch-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        top::content::check(fs::create_directory(root),"Temporary response mod directory");
        struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
        auto write=[&](int seat){
            std::ofstream(root/"package.json")<<R"({"id":"shift","version":"1","requires":{"bothnia":"15"},
              "definitions":{"play":{"preset":")"<<mission<<R"(","response.interval_s":6,"response.site.02":"",
              "response.patient_seat":)"<<seat<<"}}}";
        };
        write(w.response->patientSeat);
        {
            data::Library mod("assets/package.json",root,true,{},"shift.play");
            auto copy=mod.missions.at("shift.play").response;
            assert(copy && copy->interval==600 && copy->sites.size()+1==w.response->sites.size());
        }
        write(w.response->medicSeat);
        bool rejected=false;
        try{data::Library bad("assets/package.json",root,true,{},"shift.play");}
        catch(const std::runtime_error& error){rejected=std::string_view(error.what()).find("adjacent seats")!=std::string_view::npos;}
        assert(rejected);
        m.install();
        for(size_t i=0;i<=w.response->sites.size();++i){
            auto plan=std::make_shared<ResponsePlan>(*w.response);
            if(i==plan->sites.size()){
                plan->sites.front().point=plan->hospital;
                plan->sites.front().label="HOSPITAL PAD";
            }else std::swap(plan->sites[0],plan->sites[i]);
            auto spot=plan->sites[0].point;
            auto test=w;
            test.response=plan;
            plan->sites.front().point.x+=i==plan->sites.size()?6.f:i<2?32.f:11.f;
            plan->hospital=plan->base;
            plan->interval=100;
            float yaw=i%2?infantry::pi:0;
            auto& aircraft=test.initialVehicle;
            spot.y=test.support(spot,test.terrain.ground(spot.x,spot.z)+1.f);
            aircraft=Truck(VehicleType::direct,spot+Vec{0,aircraft.cabinLayout()->clearance,0},aircraft.definition,yaw);
            test.start=aircraft.body.pose.point({2,0,1.45f});
            test.start.y=test.support(test.start,spot.y+1.f);
            test.heading=yaw-infantry::pi*.5f;
            auto run=std::make_unique<Simulation>(test,scene.collision);
            auto& sim=*run;
            auto& v=*sim.vehicle();
            auto step=[&](Input in={}){if(!sim.pump(std::chrono::milliseconds(10),in))throw std::runtime_error("response tick");};
            for(int j=0;j<50;++j)step();
            int patient=sim.actors().get(plan->patient).host;
            auto count=sim.inventory().count();
            assert(v.seat(sim.actors().get(plan->medic).host)==plan->medicSeat);
            for(auto action:{Action::swing,Action::drive,Action::shut}){
                auto o=sim.interactionFocus(false).choices;
                assert(o.index(action)>=0);
                Input cmd;cmd.use={o.target,action,sim.inventory().revision};step(cmd);
                for(int j=0;j<90;++j)step();
            }
            bool treated=false,walked=false;
            for(int j=0;j<15000 && !v.guidance.delivered;++j){
                step();
                int medic=sim.actors().get(plan->medic).host;
                if(v.seat(medic)<0 && infantry::length(sim.actors().motion(medic).feet-sim.actors().motion(patient).feet)<1.6f)walked=true;
                if(v.seat(patient)<0 && sim.actors().patient(patient)->vitals.bleeding==0)treated=true;
                if(std::string_view(v.guidance.label.data())=="HOSPITAL")plan->hospital=spot;
            }
            auto q=v.local(sim.actors().motion(patient).feet);
            std::cout<<plan->sites.front().label<<" "<<v.guidance.label.data()<<" "<<q.x<<","<<q.z<<" medic "<<v.local(sim.actors().motion(sim.actors().get(plan->medic).host).feet).x<<" speed "<<v.speed()<<" seat "<<v.seat(patient)<<std::endl;
            assert(walked && treated && v.guidance.delivered==1 && v.seat(patient)<0);
            for(int j=0;j<110;++j)step();
            assert(sim.inventory().count()==count && v.guidance.target!=plan->sites.front().point);
            assert(sim.actors().patient(patient)->vitals.bleeding>0);
            step(Input{reset});step();
            assert(!sim.vehicle()->guidance.delivered && sim.vehicle()->guidance.target==plan->sites.front().point);
        }
        return 0;
    }

    if(argc>1){
        auto state=std::make_unique<Simulation>(w,scene.collision);
        auto& s=*state;
        auto step=[&](Input cmd={}){
            if(!s.pump(std::chrono::milliseconds(10),cmd))throw std::runtime_error("tick rejected");
        };
        for(int i=0;i<50;++i)step();
        auto focus=s.interactionFocus(false);
        auto hit=focus.hit;
        auto& v=*s.currentVehicle();
        auto options=focus.choices;
        std::cout<<"pad "<<w.start.y<<" feet "<<s.player().feet.y<<" body "<<v.body.pose.o.y
                 <<" contact "<<hit.vehiclePart<<" range "<<hit.distance<<std::endl;
        assert(options.index(Action::drive)<0 && options.index(Action::swing)>=0);
        Input open;open.use={options.target,Action::swing,s.inventory().revision};step(open);
        for(int i=0;i<85;++i)step();
        options=s.interactionFocus(false).choices;
        assert(options.index(Action::drive)>=0);
        Input cmd;cmd.use={options.target,Action::drive,s.inventory().revision};step(cmd);
        assert(s.player().seated && !v.running);
        Input pointer;pointer.pilotMouse=pointer.panelCursor=true;
        pointer.my=179;pointer.mx=-18;step(pointer);
        auto switches=s.interactionFocus(false).choices;
        assert(switches.index(Action::panelSwitch)>=0 && switches.detail=="Cabin lights");
        pointer.mx=pointer.my=0;
        pointer.use={switches.target,Action::panelSwitch,s.inventory().revision};step(pointer);
        assert(v.avionics.light);
        pointer={};pointer.pilotMouse=true;step(pointer);
        assert(!s.player().panelPointer && std::abs(s.player().pitch+.14f)<.01f);
        auto& cabin=*v.cabinLayout();
        assert(cabin.points.size()==2 && v.avionics.powered && !v.avionics.generating);
        auto t=FlightReadings::read(v,w,true);
        float datum=w.terrain.streamed?island::activeMap().roadLevel:0.f;
        assert(t.clearance<.05f && std::abs(t.altitude-v.body.pose.o.y-datum)<.01f);
        CockpitView cockpit;
        std::vector<infantry::BodyVertex> mesh;
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<600;++i){
            mesh.clear();cockpit.append(mesh,w,s.player(),v,i*2);
        }
        std::cout<<"cockpit mean us "<<std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/600
                 <<" vertices "<<mesh.size()<<" map "<<cockpit.pages.at(2).vertices.size()<<std::endl;
        assert(mesh.size()>900);
        for(int i=0;i<v.spec().capacity;++i){
            auto viewer=s.player();viewer.deck=v.spec().seats[i];
            viewer.passengerEye=v.body.pose.point(viewer.deck);
            mesh.clear();cockpit.append(mesh,w,viewer,v,1200);
            assert(mesh.empty()==(i>=cabin.stations));
        }
        auto toggle=[&](Switch sw){
            Input action;action.drive.panel=sw;step(action);
        };
        toggle(Switch::bus);assert(!v.avionics.powered);
        mesh.clear();cockpit.append(mesh,w,s.player(),v,1201);
        for(auto& page:cockpit.pages)assert(page.vertices.empty());
        toggle(Switch::bus);toggle(Switch::zoomIn);toggle(Switch::orient);
        assert(v.avionics.powered && v.avionics.zoom==1 && !v.avionics.north && v.avionics.light);
        auto slot=cabin.screens.front().sensor;
        VehiclePhysics bench;bench.enabled=true;
        auto& fault=bench.truck;fault=v;
        fault.condition[slot]=0;bench.step(w,{},{});
        mesh.clear();cockpit.append(mesh,w,s.player(),fault,1202);
        assert(!cockpit.pages[0].valid && (fault.avionics.alarms&16));
        DriveInput ack;ack.panel=Switch::ack;bench.step(w,ack,{});assert(fault.avionics.accepted&16);
        fault.condition[slot]=1;bench.step(w,{},{});assert(!(fault.avionics.accepted&16));
        cmd={};cmd.drive.collective=1;step(cmd);
        assert(v.running);
        cmd.drive.collective=-1;step(cmd);
        for(int i=0;i<1100;++i)step();
        assert(v.rpm>370 && v.running && v.avionics.generating);
        cmd={};cmd.drive.collective=1;
        for(int i=0;i<205;++i)step(cmd);
        for(int i=0;i<320;++i)step();
        std::cout<<"takeoff "<<v.body.pose.o.y-w.start.y<<" m, rpm "<<v.rpm<<std::endl;
        assert(v.body.pose.o.y>w.start.y+4 && v.body.pose.y.y>.9f);
        cmd={};cmd.pilotMouse=true;cmd.freeLook=true;cmd.mx=80;
        step(cmd);assert(s.player().seatLook>.1f);
        cmd={};cmd.pilotMouse=true;cmd.my=-60;
        step(cmd);assert(std::abs(s.player().seatLook)<.001f && v.rotor.pitch>0);
        cmd.my=-5;
        for(int i=0;i<500;++i)step(cmd);
        std::cout<<"forward "<<v.body.pose.o.z-w.start.z<<" m, up "<<v.body.pose.y.y<<std::endl;
        assert(v.body.pose.o.z>w.start.z+5);
        auto stop=s.interactionFocus(false).choices;
        assert(stop.index(Action::stopEngine)>=0);
        cmd={};cmd.use={stop.target,Action::stopEngine,s.inventory().revision};step(cmd);
        assert(!v.running && v.rpm>300);
        return 0;
    }
    auto record=lib.catalog.lookup("core.h45","vehicle");
    auto spec=std::make_shared<VehicleSpec>(data::vehicle(record,false));
    assert(spec->count==0 && spec->aircraft->engines.size()==2);
    auto& a=*spec->aircraft;
    {
        namespace fs=std::filesystem;
        auto root=fs::temp_directory_path()/("flight-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        top::content::check(fs::create_directory(root),"Temporary package directory");
        struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
        std::ofstream(root/"package.json")<<R"({"id":"sample","version":"1","requires":{"core":"1"},
          "definitions":{"asset":{"preset":"core.h45","flight.spool_s":12,"flight.sas":false},
          "map":{"preset":"core.grid_world","vehicle":"sample.asset"},
          "play":{"preset":"core.grid","world":"sample.map","network_slots":"","network_roster":"",
                  "campaign_slots":false,"actors":false,"casualty":false,"flight.allow_hover":false}}})";
        data::Library mod("assets/package.json",root,false,{},"sample.play");
        auto variant=mod.catalog.lookup("sample.asset","vehicle");
        auto rule=mod.catalog.lookup("sample.play","mission");
        auto copy=data::vehicle(variant,false,nullptr,&rule);
        assert(!copy.aircraft->allowHover && a.allowHover);
        assert(copy.aircraft->spool==12 && !copy.aircraft->sas && copy.aircraft->rpm==a.rpm);
        assert(copy.aircraft->interior->doors.size()==4);
        variant.values["interior.display.0"]="fuel 0 .2 2 .2 .2 metric 0 600 primary tank 80";
        rule.values["flight.allow_map"]="false";
        auto panel=data::vehicle(variant,false,nullptr,&rule).aircraft->interior;
        assert(!panel->navigation && panel->screens[0].page==Interior::fuel);
        auto broken=variant;
        broken.values["interior.access"]="0 1 2 3 8 3";
        bool rejected=false;
        try{(void)data::vehicle(broken,false);}catch(const std::runtime_error&){rejected=true;}
        assert(rejected);
        variant.values["flight.main"]=variant.require("flight.tail");
        bool refused=false;
        try{(void)data::vehicle(variant,false);}catch(const std::runtime_error&){refused=true;}
        assert(refused);
    }
    Truck v(VehicleType::direct,{0,15,0},spec);
    {
        auto& c=*v.cabinLayout();
        for(int i=0;i<spec->capacity;++i){
            auto eye=spec->seats[i];
            for(auto& box:spec->shell){
                Vec q=eye-box.center;
                assert(std::abs(q.x)>box.half.x+.08f || std::abs(q.y)>box.half.y+.08f || std::abs(q.z)>box.half.z+.08f);
            }
            auto door=c.access.at(i);
            Player visitor;visitor.grounded=true;visitor.eye=1.68f;
            float side=std::copysign(1.f,eye.x);
            visitor.feet=v.body.pose.point({2*side,-1.16f,eye.z});
            auto dir=v.body.pose.x*(-side);
            visitor.yaw=std::atan2(dir.x,-dir.z);
            auto closed=vehicleOptions(v,{},visitor,{});
            assert(closed.target.mount==i && closed.index(Action::swing)>=0);
            v.panels[door]={1,true};
            auto open=vehicleOptions(v,{},visitor,{});
            assert(open.index(i?Action::ride:Action::drive)>=0);
            v.panels[door]={};
        }
        UtilityModel geometry(v.type,assets(),spec.get());
        std::vector<infantry::BodyVertex> mesh;
        for(bool far:{false,true}){
            auto start=std::chrono::steady_clock::now();
            for(int i=0;i<10000;++i){mesh.clear();geometry.append(mesh,v,far);}
            std::cout<<"geometry distant "<<far<<" vertices "<<mesh.size()<<" us "<<std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/10000<<std::endl;
        }
    }
    auto clear=[](Vec,Vec){return 1.f;};
    auto nearGround=[](Vec,Vec){return .2f;};
    v.rotor.speed=a.rpm*infantry::pi/30;
    v.rotor.spool=1;v.running=true;v.rotor.collective=.53f;
    w.breeze={};
    auto low=v;
    flightLoads(v,{},w,clear);
    flightLoads(low,{},w,nearGround);
    assert(v.rotor.lift<low.rotor.lift);
    auto heavy=v;
    heavy.loads[0]=100;heavy.weigh(heavy.loads,150);
    assert(heavy.mass>v.mass+249 && heavy.centre!=v.centre);
    auto failure=v;
    failure.condition[a.engines.front().slot]=0;
    assert(failure.engineAvailable());
    failure.condition[a.engines.back().slot]=0;
    assert(!failure.engineAvailable());
    failure.running=false;failure.body.velocity.y=-16;failure.rotor.collective=.1f;
    flightLoads(failure,{},w,clear);
    assert(failure.rotor.autoPower>0);
    auto sink=v;sink.body.velocity.y=-12;
    for(int i=0;i<100;++i)flightLoads(sink,{},w,clear);
    assert(sink.rotor.vortex>.4f);
    auto trimmed=v;
    DriveInput hand;
    hand.setTrim=true;hand.throttle=.2f;
    flightLoads(trimmed,hand,w,clear);
    assert(trimmed.rotor.centring && trimmed.rotor.trimPitch==.2f);
    hand={};hand.forceTrim=true;hand.steer=.1f;
    flightLoads(trimmed,hand,w,clear);
    hand.forceTrim=false;
    flightLoads(trimmed,hand,w,clear);
    assert(trimmed.rotor.trimRoll==.1f);
    hand={};hand.clearTrim=true;hand.lever=.43f;
    flightLoads(trimmed,hand,w,clear);
    assert(!trimmed.rotor.trimRoll && !trimmed.rotor.trimPitch && trimmed.rotor.collective==.43f);
    auto assisted=v;
    DriveInput toggles; toggles.sas=toggles.trim=true;
    flightLoads(assisted,toggles,w,clear);
    assert(assisted.rotor.sas!=v.rotor.sas && assisted.rotor.trim!=v.rotor.trim);
    w.solids.clear();
    w.solids.push_back({{-400,10,-400},{400,11,400}});
    {
        VehiclePhysics rig;
        rig.enabled=true;
        rig.truck=v;
        rig.truck.rotor.collective=.38f;
        for(int i=0;i<350;++i)rig.step(w,{},{});
        auto& pose=rig.truck.body.pose;
        std::cout<<"touchdown "<<pose.o.y<<" up "<<pose.y.y<<std::endl;
        assert(std::abs(pose.o.y-12.17f)<.15f && pose.y.y>.98f);
    }
    {
        VehiclePhysics rig;rig.enabled=true;
        auto& car=rig.truck;car=v;car.body.pose.o.y=45;
        car.body.velocity={1,0,-1};
        DriveInput cmd;cmd.hover=true;
        rig.step(w,cmd,{});
        assert(car.rotor.hover);
        for(int i=0;i<1600;i++)rig.step(w,{},{});
        auto delta=car.body.pose.o-car.rotor.target;
        std::cout<<"hover drift "<<delta.x<<" "<<delta.y<<" "<<delta.z<<" speed "<<car.speed()<<std::endl;
        assert(car.rotor.hover && infantry::length(delta)<2 && car.speed()<1);
        cmd={};cmd.steer=1;
        rig.step(w,cmd,{});
        assert(!car.rotor.hover);
        cmd={};cmd.hover=true;
        rig.step(w,cmd,{});
        car.condition[a.stabiliser]=0;
        rig.step(w,{},{});
        assert(!car.rotor.hover);
    }
    for(int count:{1,6,12,30,100}){
        VehiclePhysics rig;
        rig.enabled=true;
        rig.truck=v;
        rig.others.assign(count-1,v);
        std::vector<DriveInput> commands(count);
        for(int i=0;i<count;++i){
            auto& car=rig.at(i);
            car.host=Truck::id+i;
            car.body.pose.o={float(i%10)*16,50,float(i/10)*16};
        }
        std::vector<double> times;
        using Clock=std::chrono::steady_clock;
        for(int i=0;i<220;++i){
            auto start=Clock::now();
            rig.advance(w,commands,{});
            if(i>=20)times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        }
        std::sort(times.begin(),times.end());
        std::cout<<count<<" fleet median/p95 ms "<<times[99]<<" "<<times[189]<<std::endl;
        for(int i=0;i<count;++i)assert(rig.at(i).body.pose.o.y>49);
    }
    w.solids.push_back({{3.7f,11,0},{4.1f,18,.6f}});
    VehiclePhysics strike;
    strike.enabled=true;
    strike.truck=v;
    for(int i=0;i<50;++i)strike.step(w,{},{});
    assert(strike.truck.function(a.main)<1);
    for(int count:{1,6,12,30,100}){
        std::vector<Truck> fleet(count,v);
        auto begin=std::chrono::steady_clock::now();
        for(int i=0;i<2000;++i)for(auto& car:fleet)flightLoads(car,{},w,clear);
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()/2000;
        std::cout<<count<<" disc loads ms "<<ms<<" lift "<<fleet.back().rotor.lift<<std::endl;
    }
}
