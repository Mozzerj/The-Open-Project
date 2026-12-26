// Dedicated hosts use the same package resolver, mission progress and LAN
// authority as the player, without creating a window or graphics device.
#include "lan.hpp"
#include "mission_progress.hpp"
#include <csignal>
#include <iostream>
#include <thread>

using namespace top::range;
static volatile std::sig_atomic_t stopping=0;
int main(int argc,char** argv) try {
    if(argc!=2) throw std::runtime_error("Pass the qualified mission ID");
    profiling=false;
    data::Library library("assets/package.json","Mods",false,{},argv[1]);
    auto& m=library.missions.at(argv[1]);
    m.install();
    Scene scene(m.layout,false);
    m.prepare(scene);
    MissionProgress progress(m.script.get());
    auto& world=scene.world;
    if(!progress.saved().empty()) world.initialProgress=std::make_shared<const std::string>(progress.saved());
    RangeState state(nullptr,world.casualty);
    state.initialise(world);
    lan::Session session(library,m,"host");
    std::signal(SIGINT,[](int){stopping=1;});
    std::signal(SIGTERM,[](int){stopping=1;});
    std::cout<<m.id<<" ready on UDP 27020"<<std::endl;
    auto next=std::chrono::steady_clock::now();
    while(!stopping) {
        if(!session.step(world,scene.collision,state,{})) throw std::runtime_error("Simulation stopped");
        progress.publish(state.script.snapshot,session.time()*.01);
        next+=std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
    }
    progress.publish(state.script.snapshot,session.time()*.01,true);
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
