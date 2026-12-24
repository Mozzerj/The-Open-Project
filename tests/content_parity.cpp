// The regression runner compares equivalent official and community drives here.
// Benchmark supplies identical input to the actual Jolt simulation.
#include "../src/range/benchmark.hpp"
#include "../src/range/content.hpp"
#include "../src/peak_memory.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <tuple>

using namespace top::range;
using top::content::check;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
using Ms=std::chrono::duration<double,std::milli>;

static auto drive(const data::Mission& mission) {
    mission.install();
    auto start=Clock::now();
    auto scene=std::make_unique<Scene>(mission.layout);
    mission.prepare(*scene);
    auto test=std::make_unique<Benchmark>(*scene);
    auto ready=Clock::now();
    for(int i=0;i<600;++i) test->step();
    for(int i=0;i<352;++i) test->board(i);
    for(int i=0;i<500;++i) test->drive();
    auto end=Clock::now();
    const auto& v=test->state.vehicles.truck;
    std::cout<<mission.id<<" scene_ms="<<Ms(ready-start).count()<<" simulation_ms="<<Ms(end-ready).count()
             <<" vertices="<<scene->mesh.size()<<" peak_bytes="<<top::peak_resident_bytes()
             <<" rpm="<<v.rpm<<" fuel="<<v.fuel<<" temperature="<<v.temperatureC<<'\n';
    check(v.running && v.temperatureC>v.spec().ambientC && v.fuel<v.spec().fuelLitres,"No engine activity");
    return std::tuple{v.body,v.fuel,v.temperatureC,v.rpm,scene->mesh.size(),scene->world.solids.size()};
}
int main() {
    auto dir=fs::temp_directory_path()/("top-parity-"+std::to_string(Clock::now().time_since_epoch().count()));
    check(fs::create_directory(dir),"Cannot create parity fixture");
    struct Cleanup {
        fs::path root;
        ~Cleanup(){std::error_code error; fs::remove_all(root,error);}
    } cleanup{dir};
    std::ofstream(dir/"copy.json")<<R"({
        "id":"copy","version":"1","requires":{"core":"1"},
        "definitions":{
            "truck":{"preset":"core.carrier"},
            "world":{"preset":"core.finland_world","vehicle":"copy.truck"},
            "mission":{"preset":"core.finland","world":"copy.world"},
            "engine":{"preset":"core.carrier","part.tank.litres":90,"part.engine.ambient_c":-10,
                      "part.engine.loaded_lph":45,"part.engine.thermal_seconds":10},
            "alt":{"preset":"core.finland_world","vehicle":"copy.engine"},
            "cold":{"preset":"copy.mission","world":"copy.alt"}
        }})";
    data::Library library("assets/package.json",dir);
    auto stock=drive(library.missions.at("core.finland"));
    check(stock==drive(library.missions.at("copy.mission")),"Package origin changed trajectory");
    // Optional paired runs alternate order to reduce warm-up bias.
    if(std::getenv("TOP_COMPARE_CONTENT")) for(int pass=0;pass<4;++pass) {
        for(int i=0;i<2;++i) {
            auto id=(i+pass)%2 ? "core.finland" : "copy.mission";
            check(stock==drive(library.missions.at(id)),"Repeated run diverged");
        }
    }
    auto modified=drive(library.missions.at("copy.cold"));
    check(std::get<1>(modified)>89 && std::get<2>(modified)!=std::get<2>(stock),"Engine override did not apply");
    std::cout<<"PASS shared packaged Finland crew, drive, fuel and thermal state\n";
}
