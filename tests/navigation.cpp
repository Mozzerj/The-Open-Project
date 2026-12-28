// Public mission integration, door control, route validation and replay.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include <iostream>
#include <chrono>
#include <cassert>
using namespace top::range;
int main(int argc,char** argv){
    data::Library lib("assets/package.json","docs/authoring/sandbox",false,{},"sandbox.navigation");
    auto& mission=lib.missions.at("sandbox.navigation");
    mission.install();
    Scene map(mission.layout,false);mission.prepare(map);auto& w=map.world;
    auto& settings=assets().perception.navigation;
    assert(settings.enabled() && settings.profiles.at(1).vehicle);
    auto start=[&]{
        auto state=std::make_unique<RangeState>(nullptr,w.casualty);
        state->initialise(w);return state;
    };
    auto a=start(),copy=start();
    auto& p=settings.profiles[0];
    nav::Route probe;
    assert(a->navigation.plan(w,{0,0,4},{0,0,-9},p,probe,0));
    assert(probe.nodes>0 && probe.corners.size()>1);
    Vec last{0,0,4};
    for(auto pt:probe.corners){
        float cost;
        assert(nav::straight(w,last,pt,p,cost));
        last=pt;
    }
    auto time=[&](bool cold){
        std::vector<double> us;
        for(int i=0;i<100;++i){
            if(cold)a->navigation.tiles.clear();
            auto before=std::chrono::steady_clock::now();
            assert(a->navigation.plan(w,{0,0,4},{0,0,-9},p,probe,i));
            us.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-before).count());
        }
        std::sort(us.begin(),us.end());
        std::cout<<(cold?"cold":"cached")<<" us p50 "<<us[49]<<" p95 "<<us[94]<<" p99 "<<us[98]<<std::endl;
    };
    time(true);time(false);
    World blocked=w;
    auto gate=w.initial;
    blocked.dynamic=gate;
    float cost;
    assert(nav::straight(blocked,{11,0,4},{11,0,12},p,cost));
    gate.at(0).locked=true;
    assert(!nav::straight(blocked,{11,0,4},{11,0,12},p,cost));
    auto first=a->navigation.get(blocked,{11,0,4},p,1);
    gate.at(0).locked=false;
    assert(first!=a->navigation.get(blocked,{11,0,4},p,2));
    Vec screen;
    assert(nav::cover(w,settings,p,{0,0,4},{0,1,-9},screen,{},0,0));
    bool around=false,entered=false,opened=false;
    auto step=[&](auto& state){assert(state.tick(w,map.collision,{}));};
    for(int t=0;t<2200;++t){
        step(*a);
        if(t==70)for(int i:{0,1}){
            auto guard=a->actors.motion(a->actors.at(i).host);
            assert(guard.lowReady && guard.lowered>.99f);
        }
        if(t==150){
            Bytes save;StateArchive{save,false}.state(*a,w);StateArchive{save,true}.state(*copy,w);
        }else if(t>150){
            step(*copy);
            assert(a->senses.data.routes==copy->senses.data.routes);
        }
        auto guard=a->actors.at(0).feet(),second=a->actors.at(1).feet();
        around|=guard.z<-8.4f;entered|=second.z>11.4f;
        opened|=a->objects.at(0).yaw>1;
    }
    assert(around && entered && opened);
    MissionProgram program;program.name="navigation";
    program.source=R"(mission.onStart(()=>{
        if(!mission.navigation(1).status)throw Error("No route");
        mission.replan(1);
    });)";
    MissionScript js;js.advance(program,a->scriptInput());
    assert(a->senses.data.routes.at(0).status==nav::Status::idle);
    auto profiles=settings.profiles;
    // Pass a Mods directory containing the compiled Bothnia package to
    // exercise the release survey. Normal CI also works from a clean clone.
    const char* id=argc>1?"bothnia.explore":"core.island";
    data::Library stock("assets/package.json",argc>1?argv[1]:"",false,{},id);
    auto& island=stock.missions.at(id);
    island.install();
    Scene land(island.layout,false);
    island.prepare(land);
    Soil soil;
    soil.start(land.world.soilArea);
    if(soil.area.enabled())land.world.terrain.soil=&soil;
    for(auto& profile:profiles){
        nav::Regional regional;
        Vec via;
        int visited=0;
        assert(regional.next(land.world,{0,0,-166},{2000,0,-166},profile,via,visited));
        std::cout<<id<<" "<<profile.id<<" expanded "<<visited<<std::endl;
    }
    std::cout<<"PASS navigation"<<std::endl;
}
