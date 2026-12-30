// Dedicated hosts use the same package resolver, mission progress and LAN
// authority as the player, without creating a window or graphics device.
#include "lan.hpp"
#include "mission_progress.hpp"
#include "../engine/persistence/campaign.hpp"
#include <csignal>
#include <iostream>
#include <thread>

using namespace top::range;
static volatile std::sig_atomic_t stopping=0;
int main(int argc,char** argv) try {
    if(argc==2 && std::string_view(argv[1])=="--prepare-navigation"){
        // Packaging checks the player catalogue (models and menu missions) offline.
        // Release its data before preparing the normal dedicated-host catalogue.
        {
            data::Library player("assets/package.json","Mods",true);
            std::cout<<"Validated "<<player.missions.size()<<" missions and "
                     <<player.backgrounds.size()<<" backgrounds\n";
        }
        data::Library library("assets/package.json","Mods",false);
        for(auto& [id,m]:library.missions)if(m.paths.perception.navigation.enabled()){
            BindingScope selected(m.resolve());
            Scene scene(m.layout,false);
            m.prepare(scene,true);
            std::cout<<"Navigation "<<id<<" pages "<<scene.world.navigation->pages.size()<<'\n';
        }
        return 0;
    }
    if(argc<2 || argc>4) throw std::runtime_error("Pass a mission ID and optional campaign slot and fork destination");
    profiling=false;
    data::Library index("assets/package.json","Mods",false,{},{},true);
    data::Library library(index.catalog,argv[1],false,true);
    auto& m=library.missions.at(argv[1]);
    BindingScope selected(m.resolve());
    Scene scene(m.layout,false);
    m.prepare(scene);
    auto profile=m.selectCampaign(scene.world,argc>=3?argv[2]:"",true);
    Campaign campaign(profile,m.id);
    MissionProgress progress(profile.enabled()?nullptr:m.script.get());
    auto& world=scene.world;
    if(!progress.saved().empty()) world.initialProgress=std::make_shared<const std::string>(progress.saved());
    RangeState state(nullptr,world.casualty);
    state.initialise(world);
    auto committed=campaign.resume(state,world);
    if(argc==4) {
        if(!top::content::identifier(argv[3]) || std::string_view(argv[3]).size()>32)
            throw std::runtime_error("Invalid destination slot");
        campaign.fork(m.id,"host-"+std::string(argv[3]),state,world,committed);
        return 0;
    }
    lan::Session session(library,m,"host");
    std::signal(SIGINT,[](int){stopping=1;});
    std::signal(SIGTERM,[](int){stopping=1;});
    std::cout<<m.id<<" ready on UDP 27020"<<std::endl;
    using Clock=std::chrono::steady_clock;
    top::SessionClock clock;
    auto last=Clock::now()-top::tickDuration;
    while(!stopping) {
        auto now=Clock::now();
        auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(now-last);
        last=now;
        if(!clock.pump(elapsed,[&](auto) {
            auto before=state.contacts.tick;
            if(!session.step(world,scene.collision,state,{},campaign.enabled() && !profile.runEmpty)) return false;
            if(before!=state.contacts.tick) ++committed;
            return true;
        }))
            throw std::runtime_error("Simulation stopped");
        campaign.publish(state,world,committed);
        progress.publish(state.script.snapshot,session.time()*.01);
        if(clock.pending()<top::tickDuration)
            std::this_thread::sleep_until(now+(top::tickDuration-clock.pending()));
        else std::this_thread::yield();
    }
    clock.stop();
    campaign.publish(state,world,committed,true);
    campaign.finish();
    progress.publish(state.script.snapshot,session.time()*.01,true);
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
