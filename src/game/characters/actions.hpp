// Simulation borrows requests only for this tick. Existing timed actions own
// their locks until the next validated commit or interruption. Scratch retains
// capacity, never authoritative state or references across a restart.
#pragma once
#include "../../engine/core/memory.hpp"
#include "../../range/player.hpp"
#include <algorithm>

namespace top::range {
struct Resources {
    int actor{},item=-1,other=-1,patient{},wound=-1,vehicle{},seat=-1;
    int container=-1;
    bool includes(int id) const {return id>=0 && (item==id || other==id);}
    bool ownsAncestor(const Resources& b,const Inventory* kit) const {
        if(!kit || (item<0 && other<0)) return false;
        for(int child:{b.item,b.other,b.container})
            while(kit->valid(child)) {
                child=kit->where(child).host;
                if(includes(child)) return true;
            }
        return false;
    }
    bool clashes(const Resources& b,const Inventory* kit=nullptr) const {
        return actor==b.actor || includes(b.item) || includes(b.other) || includes(b.container) || b.includes(container) ||
            ownsAncestor(b,kit) || b.ownsAncestor(*this,kit) ||
            (patient && patient==b.patient && wound>=0 && wound==b.wound) ||
            (vehicle && vehicle==b.vehicle && seat>=0 && seat==b.seat);
    }
};
struct Reservations {
    struct Request { Resources needs; Input* input; Result* result; };
    Scratch<Resources> held;
    Scratch<Request> fresh;
    bool operator==(const Reservations&) const {return true;}
    void begin() { held.beginUse(); fresh.beginUse(); }
    void settle(std::uint64_t tick,const Inventory* kit=nullptr) {
        auto& requests=fresh.values;
        if(requests.empty()) return;
        // Only shared physical actions enter this queue. Sort independently
        // of peer iteration and rotate equal-tick ties within each conflict.
        std::sort(requests.begin(),requests.end(),[](auto& a,auto& b){return a.needs.actor>b.needs.actor;});
        for(std::size_t i=0;i<requests.size();++i) {
            auto& r=requests[i];
            if(!r.input) continue;
            std::size_t count=1;
            for(auto j=i+1;j<requests.size();++j)
                if(requests[j].input && r.needs.clashes(requests[j].needs,kit)) ++count;
            auto skip=tick%count;
            auto chosen=i;
            for(auto j=i+1;skip && j<requests.size();++j)
                if(requests[j].input && r.needs.clashes(requests[j].needs,kit) && !--skip) chosen=j;
            std::swap(r,requests[chosen]);
            if(std::any_of(held.values.begin(),held.values.end(),[&](auto& h){return h.clashes(r.needs,kit);})) {
                r.input->transfer={};
                r.input->use={};
                r.input->reload=false;
                *r.result=Result::busy;
            } else held.values.push_back(r.needs);
        }
        requests.clear();
    }
};
}
