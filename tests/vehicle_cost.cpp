// Vehicle profiling uses this to estimate per-step cost.
// It runs repeatable chassis workloads and reports the measured simulation time.
// Standalone adapter cost. Each instance has its own identical grid and
// collision broad phase. This measures isolated work, not convoy behaviour.
#include "../src/range/scene.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;
int main() {
    Scene grid(Scene::Layout::grid,false);
    using Clock=std::chrono::steady_clock;
    for(int count:{1,10,50,100,250}) {
        std::vector<VehiclePhysics> worlds(count);
        for(auto& world:worlds) world.enabled=true;
        auto sample=[&](int ticks,DriveInput controls) {
            auto start=Clock::now();
            for(int i=0;i<ticks;++i)
                for(auto& world:worlds) world.step(grid.world,controls,{});
            return std::chrono::duration<double,std::micro>(Clock::now()-start).count()/ticks;
        };
        double idle=sample(1000,{});
        DriveInput start;
        start.ignition=start.parking=true;
        double cold=sample(1,start)/count;
        double drive=sample(300,{.throttle=.92f});
        for(auto& v:worlds) if(v.truck!=worlds.front().truck || v.truck.speed()<3) return 1;
        std::cout<<"count="<<count<<" parked_us="<<idle<<" startup_us_each="<<cold
                 <<" driving_us="<<drive<<" z="<<worlds.front().truck.body.pose.o.z<<std::endl;
    }
}
