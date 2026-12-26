// M08 measures shared Jolt worlds with fixed controls. Scene supplies the
// flat surface. This executable leaves gameplay and renderer settings alone.
#include "../../src/range/scene.hpp"
#include "../../src/range/fleet_probe.hpp"
#include <chrono>
#include <ctime>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <iostream>

using namespace top::range;
// Measure CPU separately so a descheduled process cannot look like solver work.
static double cpuUs() {
#ifdef _WIN32
    FILETIME created,exited,kernel,user;
    if(!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user)) throw std::runtime_error("Thread times");
    auto us=[](FILETIME v){return (double(v.dwHighDateTime)*4294967296.+v.dwLowDateTime)*.1;};
    return us(user)+us(kernel);
#else
    timespec t{};
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) throw std::runtime_error("Thread times");
    return double(t.tv_sec)*1e6+t.tv_nsec*.001;
#endif
}
static void terrain(const char* name,Vec start,bool deform,bool obstacles,float yaw=0) {
    Scene scene(Scene::Layout::grid,false);
    auto& world=scene.world;
    Soil ground;
    ground.start(world.soilArea);
    if(deform) world.terrain.soil=&ground;
    VehiclePhysics fleet;
    fleet.enabled=true;
    fleet.truck=Truck(VehicleType::direct,start,{},yaw);
    std::uint64_t signature=14695981039346656037ull;
    auto hash=[&](const auto& data){for(unsigned char b:data) signature=(signature^b)*1099511628211ull;};
    fleetProbe={};
    for(int tick=0;tick<500;++tick) {
        DriveInput control{};
        control.parking=control.ignition=tick==80;
        control.throttle=tick>=80 && tick<380 ? .72f : 0;
        control.brake=tick>=380 ? 1.f : 0;
        control.steer=tick>180 && tick<240 ? .17f : 0;
        float x=tick<120 ? 7.f : .8f;
        Box block{{x,0,start.z+1.55f},{x+.4f,.33f,start.z+2.15f}};
        bool present=obstacles && tick<170;
        fleet.step(world,control,present ? std::span<const Box>(&block,1) : std::span<const Box>{});
        if(deform) ground.commit();
        if(tick%10==9) hash(fleet.suspensionState());
        if(!std::isfinite(fleet.truck.speed())) throw std::runtime_error("Invalid vehicle");
    }
    if(deform) {
        if(ground.tiles.empty()) throw std::runtime_error("Expected tyre deformation");
        hash(ground.save());
    }
    std::cout<<name<<" state="<<signature<<" z="<<fleet.truck.body.pose.o.z
             <<" casts="<<fleetProbe.casts<<" direct="<<fleetProbe.direct<<" planar="<<fleetProbe.planar<<std::endl;
}

int main(int argc,char** argv) {
    terrain("rough",{-26,.89f,23},false,false,infantry::pi);
    terrain("mud",{8,.89f,64},true,false);
    terrain("obstacle",{0,.89f,-20},false,true);
    Scene grid(Scene::Layout::flat,false);
    using Clock=std::chrono::steady_clock;
    for(int count:{1,5,20,50,150}) {
        if(argc>1 && count!=std::stoi(argv[1])) continue;
        VehiclePhysics fleet;
        fleet.enabled=true;
        for(int i=0;i<count;++i) {
            if(i) fleet.others.emplace_back();
            auto& v=fleet.at(i);
            v.host=Truck::id+i;
            v.body.pose.o={float(i%15)*6-42,.89f,-30.f-float(i/15)*8};
        }
        std::vector<DriveInput> input(count);
        // Hash explicit Jolt state outside the timed section to detect
        // changed suspension or wake behaviour even at identical speed.
        std::uint64_t signature=14695981039346656037ull;
        auto batch=[&](const char* name,int active,int ticks) {
            std::vector<double> times;
            times.reserve(ticks);
            fleetProbe={};
            auto cpu=cpuUs();
            for(int t=0;t<ticks;++t) {
                for(int i=0;i<count;++i) {
                    auto& v=fleet.at(i);
                    input[i]={};
                    input[i].parking=(i<active)==v.park;
                    input[i].ignition=(i<active)!=v.running;
                    input[i].throttle=i<active?.6f:0.f;
                }
                auto start=Clock::now();
                fleet.advance(grid.world,input,{});
                times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
            }
            cpu=(cpuUs()-cpu)/ticks;
            int moving=0;
            for(int i=0;i<count;++i) {
                auto& v=fleet.at(i);
                if(!std::isfinite(v.speed()) || v.running!=(i<active)) throw std::runtime_error("Fleet state");
                moving+=v.speed()>.1f;
            }
            for(unsigned char b:fleet.suspensionState()) signature=(signature^b)*1099511628211ull;
            double first=times.front();
            int late=0,worst=0;
            for(double us:times) { late=us>10000 ? late+1 : 0; worst=std::max(worst,late); }
            std::sort(times.begin(),times.end());
            std::cout<<count<<" "<<name<<" first_us="<<first<<" p50="<<times[ticks/2]
                     <<" p95="<<times[ticks*95/100]<<" p99="<<times[ticks*99/100]
                     <<" moving="<<moving<<" state="<<signature<<" consecutive_misses="<<worst
                     <<" cpu_mean_us="<<cpu<<std::endl;
            const auto& p=fleetProbe;
            if(p.update) std::cout<<"  mean_us input="<<1000*p.input/ticks<<" collision="<<1000*p.collision/ticks
                <<" wheels="<<1000*p.wheels/ticks<<" remaining_update="<<1000*(p.update-p.wheels)/ticks
                <<" readback="<<1000*p.readback/ticks<<" casts="<<p.casts/ticks<<" groups="<<p.groups/ticks
                <<" direct="<<p.direct/ticks<<" planar="<<p.planar/ticks<<" reused="<<p.reuse/ticks
                <<" support="<<1000*p.support/ticks<<" forces="<<1000*p.forces/ticks
                <<" steps="<<p.forceSteps<<" transitions="<<p.switches<<" asleep="<<p.idleTicks
                <<" load="<<p.load<<" slip="<<p.slip<<" impulse="<<p.driveImpulse<<std::endl;
        };
        batch("parked",0,200);
        batch("wake",1,300);
        batch("one",1,150);
        batch("all",count,200);
        batch("settle",0,800);
        batch("rest",0,150);
        batch("restart",count,100);
    }
}
