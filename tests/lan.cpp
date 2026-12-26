// Run alongside the dedicated host. Verify a guest acquires an authored slot,
// receives authoritative motion and cannot trigger a global reset.
#include "../src/range/lan.hpp"
#include <steam/isteamnetworkingutils.h>
#include <thread>
#include <iostream>

using namespace top::range;
int main(int argc,char** argv) try {
    const bool exchange=argc==3 && std::string_view(argv[2])=="exchange";
    if(argc!=2 && !exchange) return 2;
    data::Library library("assets/package.json","Mods",false,{},argv[1]);
    auto& m=library.missions.at(argv[1]);
    m.install();
    Scene scene(m.layout,false);
    m.prepare(scene);
    RangeState state(nullptr,scene.world.casualty);
    state.initialise(scene.world);
    lan::Session peer(library,m,"127.0.0.1");
    SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_FakePacketLag_Send,35);
    SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_FakePacketLag_Recv,35);
    if(std::getenv("TOP_TEST_LOSS")) {
        SteamNetworkingUtils()->SetGlobalConfigValueFloat(k_ESteamNetworkingConfig_FakePacketLoss_Send,4.f);
        SteamNetworkingUtils()->SetGlobalConfigValueFloat(k_ESteamNetworkingConfig_FakePacketReorder_Recv,3.f);
    }
    if(exchange) {
        int original=0;
        for(int i=0;i<600;++i) {
            peer.step(scene.world,scene.collision,state,{});
            if(peer.slot()) {
                if(!original) original=peer.slot();
                if(original!=peer.slot()) {
                    std::cout<<"handover "<<original<<" "<<peer.slot()<<std::endl;
                    std::this_thread::sleep_for(std::chrono::milliseconds(160));
                    return 0;
                }
                int wanted=m.slots.at(original==m.slots.front()?1:0);
                if(i%20==0 && !peer.requestCharacter(wanted)) return 1;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        throw std::runtime_error("Reciprocal handover timed out");
    }
    bool acknowledged=false;
    int shots=0,loaded=0,age=0;
    bool predicted=false;
    int hat=-1;
    Store destination;
    bool transferred=false;
    Vec start{};
    bool ready=false;
    for(int i=0;i<600;++i) {
        Input input;
        input.keys=(age<38 ? unsigned(forward) : 0u)|reset;
        input.fire=ready && age==4;
        // One lease changes equipment after its shot is acknowledged. A
        // reconnect sees the same item in the bag and equips it again.
        auto& kit=state.inventory;
        if(ready && peer.slot()==m.slots.front() && age>30 && age%20==0 && !transferred && kit.loaded()==loaded-1) {
            if(hat<0) {
                hat=kit.first(Store::head);
                destination=kit.contents(Store::ruck);
                if(hat<0) {
                    for(int j=0;j<kit.count();++j)
                        if(kit.where(j)==destination && kit.info(j).socket==Store::head) hat=j;
                    destination=Store::head;
                }
            }
            if(hat>=0) input.transfer=kit.request({hat,kit.where(hat),destination});
        }
        auto old=state.player.feet;
        int tick=peer.time();
        peer.step(scene.world,scene.collision,state,input);
        peer.drainReceipts([&](int,Result){acknowledged=true;});
        if(peer.slot()) {
            if(!ready) {
                start=state.player.feet;
                shots=state.weapon.shots;
                loaded=state.inventory.loaded();
                ready=true;
            } else if(tick==peer.time() && old!=state.player.feet) predicted=true;
            if(peer.slot()!=m.slots.front() || (hat>=0 && kit.where(hat)==destination)) transferred=true;
            ++age;
            if(age>65 && acknowledged && (!state.soil.weather.layout || state.soil.weather.step>0) && transferred && infantry::length(state.player.feet-start)>.4f && predicted &&
               state.weapon.shots==shots+1 && state.inventory.loaded()==loaded-1) {
                // Let the normal close notification leave the process before GNS shutdown.
                SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_FakePacketLag_Send,0);
                SteamNetConnectionRealTimeStatus_t stats{};
                if(peer.transportStats(stats))
                    std::cerr<<"GNS bytes/s in="<<stats.m_flInBytesPerSec<<" out="<<stats.m_flOutBytesPerSec
                             <<" pending="<<stats.m_cbPendingReliable<<" ping_ms="<<stats.m_nPing<<std::endl;
                std::cout<<m.id<<" slot "<<peer.slot()<<" moved and fired at "<<peer.time()<<std::endl;
                return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::cerr<<"Guest state "<<peer.slot()<<" "<<age<<" "<<predicted<<" shots "<<shots<<" -> "<<state.weapon.shots
             <<" ammo "<<loaded<<" -> "<<state.inventory.loaded()<<" distance "<<infantry::length(state.player.feet-start)<<std::endl;
    return 1;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
