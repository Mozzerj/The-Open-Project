// Vehicle profiling uses this to measure how terrain changes under traffic.
// It advances the linked vehicle backend over a controlled surface.
// Isolate a loaded Jolt world and the soil commit, excluding rendering.
#include "../src/range/scene.hpp"
#include <iostream>
#include <chrono>

using namespace top::range;
int main() {
    Scene scene(Scene::Layout::grid,false);
    for(int trial=0;trial<4;++trial) {
        auto world=scene.world;
        Soil soil;
        soil.area=world.soilArea;
        world.terrain.soil=&soil;
        VehiclePhysics physics;
        physics.enabled=true;
        auto& v=physics.truck;
        v.body.pose.o=trial==0 ? Vec{1,.89f,45} : Vec{8,.89f,64};
        v.running=true;
        v.park=false;
        v.soft=trial==2;
        if(trial==3) v.weigh({},550);
        auto rut=[&] {
            int depth=0;
            for(auto& [key,tile]:soil.tiles)
                for(auto& [offset,node]:tile.nodes) depth=std::max(depth,node.depth);
            return depth;
        };
        int settled=0;
        auto start=std::chrono::steady_clock::now();
        for(int k=0;k<800;++k) {
            physics.step(world,{.throttle=k<300 ? 0.f : 1.f},{});
            soil.commit();
            if(k==299) settled=rut();
        }
        double micros=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/800;
        int depth=rut();
        std::cout<<"trial "<<trial<<" z "<<v.body.pose.o.z<<" speed "<<v.speed()
                 <<" settled_mm "<<settled<<" depth_mm "<<depth<<" bytes "<<soil.save().size()<<" us/tick "<<micros<<std::endl;
        if(depth<=0 || !std::isfinite(v.speed())) return 1;
    }
}
