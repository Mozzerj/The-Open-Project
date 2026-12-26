// The LAN host and retention tests share the slow-reader policy. Bound the
// per-peer dirty index and restart from current state after sustained pressure.
#pragma once
#include "soil.hpp"

namespace top::range::lan {
struct Delivery {
    static constexpr std::size_t maxPatches=1024;
    std::map<int,Soil::Dirty> patches;
    int cursor=0; // Next sparse key, independent of iterator lifetime.
    int blockedSince{},lastRestart{},attempts{},oldest{};
    bool restart{},rebuilding{},disconnected{};
    void dirty(int tile,const Soil::Dirty& b,int now) {
        if(restart) return;
        if(patches.size()>=maxPatches && !patches.contains(tile)) {
            restart=true;
            return;
        }
        if(patches.empty()) oldest=now;
        auto& p=patches[tile];
        p.x0=std::min(p.x0,b.x0); p.z0=std::min(p.z0,b.z0);
        p.x1=std::max(p.x1,b.x1); p.z1=std::max(p.z1,b.z1);
    }
    void pressure(bool stalled,int now) {
        if(!stalled) blockedSince=0;
        else if(!blockedSince) blockedSince=now;
        if((blockedSince && now-blockedSince>=200) || (!patches.empty() && now-oldest>=500))
            restart=true;
        if(restart && blockedSince && now-blockedSince>=1000) disconnected=true;
    }
    void begin(int now) {
        if(now-lastRestart>3000) attempts=0;
        if(++attempts>3) {disconnected=true;return;}
        lastRestart=now;
        restart=false;
        rebuilding=true;
        cursor=0;
        patches.clear();
        blockedSince=0;
    }
};
}
