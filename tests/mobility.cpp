// The mobility and island options check vehicle progress under different soil conditions.
// Benchmark supplies reproducible crew and throttle inputs for the Jolt vehicle.
// Offline comparison. Each case starts with undisturbed terrain and the same crew.
#include "../src/range/benchmark.hpp"
#include <iostream>
using namespace top::range;
int main(int argc,char** argv) {
    int mode=argc>1 ? std::stoi(argv[1]) : 0;
    bool ordinary=argc>2 && std::string_view(argv[2])=="ordinary";
    bool sector=argc>2 && std::string_view(argv[2])=="island";
    Scene scene(sector ? Scene::Layout::island : Scene::Layout::finland,false);
    float finish=sector ? 456.f : 170.f;
    if(ordinary) scene.world.soilArea.classify=[](float x,float z) {
        auto surface=finland::material(x,z);
        return surface==SurfaceType::deep ? SurfaceType::mud : surface;
    };
    Benchmark run(scene);
    for(int i=0;i<600;++i) run.step();
    for(int i=0;i<352;++i) run.board(i);
    auto& v=run.state.vehicles.truck;
    std::vector<double> cost;cost.reserve(12000);
    int slow=0,contacts=0,all=0;
    float minimum=100,peak=0;
    while(run.driveTicks<(sector ? 12000 : 6800) && v.body.pose.o.z<finish && slow<300) {
        vehicleStepMs=0;
        run.drive(mode&1,mode&2,mode&4,sector ? koivu::road : finland::track);
        cost.push_back(vehicleStepMs);
        int touching=0;
        for(int j=0;j<v.spec().count;++j) touching+=v.wheels[j].contact;
        contacts+=touching;
        all+=touching==v.spec().count;
        if(run.driveTicks<=400) continue;
        slow=v.speed()<.3f ? slow+1 : 0;
        minimum=std::min(minimum,v.speed());
        peak=std::max(peak,workStats.rolling);
    }
    std::cout<<(sector ? "island" : ordinary ? "ordinary" : "mixed")<<" mode="<<mode<<" ticks="<<run.driveTicks
             <<" z="<<v.body.pose.o.z<<" min="<<minimum<<" contacts="<<float(contacts)/run.driveTicks
             <<" all="<<float(all)/run.driveTicks<<" peak_drag="<<peak<<" bogged="<<(slow>=300)<<'\n';
    if(!cost.empty()) {
        std::sort(cost.begin(),cost.end());
        std::cout<<"Vehicle ms p50="<<cost[cost.size()/2]<<" p95="<<cost[cost.size()*95/100]<<" p99="<<cost[cost.size()*99/100]<<"\n";
    }
    return slow==300 || !(v.body.pose.o.z>=finish) ? 1 : 0;
}
