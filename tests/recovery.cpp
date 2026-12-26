// build_network.py launches this server and guest in an isolated directory.
// Exercise real transport recovery after a whole dirty index overflows,
// including a cleared tile that is absent from the replacement baseline.
#include "../src/range/lan.hpp"
#include <fstream>
#include <iostream>
#include <thread>

using namespace top::range;
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    const bool host=std::string_view(argv[1])=="host";
    data::Library library("assets/package.json","Mods",false,{},"core.grid");
    auto& mission=library.missions.at("core.grid");
    mission.install();
    Scene scene(mission.layout,false);
    mission.prepare(scene);
    auto& w=scene.world;
    w.vehicles=false; // Synthetic network tiles need no physical heightfields.
    auto& area=w.soilArea;
    area.x=-128;
    area.z=-128;
    area.columns=33;
    area.rows=33;
    area.surfaces.assign(area.columns*area.rows,SurfaceType::mud);
    RangeState state(nullptr,w.casualty);
    state.initialise(w);
    auto& soil=state.soil;
    lan::Session session(library,mission,host?"host":"127.0.0.1");
    if(host) {
        soil.write(1,1,{20});
        std::cout<<"ready"<<std::endl;
    }
    bool started=false;
    for(int frame=0;frame<1500;++frame) {
        if(host && !started && std::filesystem::exists("joined")) {
            for(int k=0;k<area.columns*area.rows;++k) {
                soil.write((k%area.columns)*80+1,(k/area.columns)*80+1,{80});
                if(k!=1) soil.write((k%area.columns)*80+1,(k/area.columns)*80+1,{});
            }
            started=true;
        }
        if(!session.step(w,scene.collision,state,{})) return 1;
        if(!host && session.slot()) {
            if(!started && soil.node(1,1).depth==20) {
                std::ofstream("joined")<<1;
                started=true;
            }
            if(started && soil.restoreEpoch>=2 && soil.node(1,1).depth==0 && soil.node(81,1).depth==80) {
                std::ofstream("recovered")<<1;
                std::cout<<"PASS LAN overflow, baseline replacement and clear"<<std::endl;
                return 0;
            }
        }
        if(host && std::filesystem::exists("recovered")) return 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    throw std::runtime_error("Recovery timeout");
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
