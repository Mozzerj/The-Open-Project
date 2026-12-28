// Test the shared package compiler and the real Jolt fleet. A staged build
// also exercises crew entry and control on the generated Meridia airfield.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include "../src/range/rotorcraft.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace top::range;
int main(int argc,char**){
    data::Library lib("assets/package.json",{},argc>1,{},argc>1?"bothnia.flight":"core.grid");
    auto& m=lib.missions.at(argc>1?"bothnia.flight":"core.grid");
    m.install();
    Scene scene(m.layout,argc>1);m.prepare(scene);
    auto& w=scene.world;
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
        assert(options.index(Action::drive)>=0);
        Input cmd;cmd.use={options.target,Action::drive,s.inventory().revision};step(cmd);
        assert(s.player().seated && !v.running);
        cmd={};cmd.drive.collective=1;step(cmd);
        assert(v.running);
        cmd.drive.collective=-1;step(cmd);
        for(int i=0;i<1100;++i)step();
        assert(v.rpm>370 && v.running);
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
        variant.values["flight.main"]=variant.require("flight.tail");
        bool refused=false;
        try{(void)data::vehicle(variant,false);}catch(const std::runtime_error&){refused=true;}
        assert(refused);
    }
    Truck v(VehicleType::direct,{0,15,0},spec);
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
