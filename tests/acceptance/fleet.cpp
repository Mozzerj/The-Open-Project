// M08 measures shared Jolt worlds with fixed controls. Scene supplies the
// flat surface. This executable leaves gameplay and renderer settings alone.
#include "../../src/range/scene.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;
int main() {
    Scene grid(Scene::Layout::flat,false);
    using Clock=std::chrono::steady_clock;
    for(int count:{1,5,20,50,150}) {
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
                     <<" moving="<<moving<<" state="<<signature<<" consecutive_misses="<<worst<<std::endl;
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
