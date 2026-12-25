// Run alongside the dedicated host. Verify a guest acquires an authored slot,
// receives authoritative motion and cannot trigger a global reset.
#include "../src/range/lan.hpp"
#include <thread>
#include <iostream>

using namespace top::range;
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    data::Library library("assets/package.json","Mods",false,{},argv[1]);
    auto& m=library.missions.at(argv[1]);
    m.install();
    Scene scene(m.layout,false);
    m.prepare(scene);
    RangeState state(nullptr,scene.world.casualty);
    state.initialise(scene.world);
    lan::Session peer(library,m,"127.0.0.1");
    Vec start{};
    bool ready=false;
    for(int i=0;i<600;++i) {
        Input input;
        input.keys=forward|reset;
        peer.step(scene.world,scene.collision,state,input);
        if(peer.slot()) {
            if(!ready) { start=state.player.feet; ready=true; }
            if(infantry::length(state.player.feet-start)>.4f) {
                std::cout<<m.id<<" slot "<<peer.slot()<<" moved at "<<peer.time()<<std::endl;
                return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return 1;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
