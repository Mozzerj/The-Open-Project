// content.hpp and player_health.hpp use this file to match a treatment with an accessible supply and track its duration.
// It uses actors.hpp to publish character poses, health and access after each tick.
#pragma once
#include "actors.hpp"

namespace top::range {
struct Procedure { Action action; Item supply; int ticks; };
struct Treatments { std::vector<Procedure> values{
    {Action::dress,Item::dressing,250},{Action::pressure,Item::pressure,350},
    {Action::tourniquet,Item::tourniquet,300},{Action::splint,Item::splint,500},
    {Action::seal,Item::seal,300}
}; };
inline const auto& treatments() {
    static const Treatments fixture{};
    return installed && installed->care ? installed->care->values : fixture.values;
}

// Treatment permission permits use in place, never transfer to the helper.
inline int supplyFor(const Inventory& kit,int host,Item kind,int helper=Store::player) {
    for(int owner:{host,helper}) {
        int best=-1;
        for(int i=0;i<kit.count();++i) {
            if(!(kit.treatments(i) & (1u<<unsigned(kind))) || !pocket(kit.where(i))) continue;
            Store root=kit.parent(kit.where(i));
            if(root.host!=owner || !wearable(root)) continue;
            if(best<0 || kit.access(kit.where(i))<kit.access(kit.where(best))) best=i;
        }
        if(best>=0 || owner==helper) return best;
    }
    return -1;
}
enum class Finding { none,clear,bleeding,fracture,covered,responsive,unresponsive,absent,weak,rapid,steady,laboured,regular };
inline Finding inspect(const infantry::Patient& p,Site site,Action a) {
    auto& v=p.vitals;
    if(a==Action::response) return v.awake() ? Finding::responsive : Finding::unresponsive;
    if(a==Action::pulse) return v.pulse<=0 ? Finding::absent : v.circulation<.55f ? Finding::weak :
                                v.pulse>105 ? Finding::rapid : Finding::steady;
    if(a==Action::breathing) return v.breathing<=0 ? Finding::absent :
                                   v.breathing<.75f ? Finding::laboured : Finding::regular;
    if(p.candidate(site,Action::dress)>=0 || p.candidate(site,Action::pressure)>=0) return Finding::bleeding;
    if(p.candidate(site,Action::splint)>=0) return Finding::fracture;
    return p.applied[int(site)] ? Finding::covered : Finding::clear;
}
struct Care {
    Use current{};
    int supply=-1,wound=-1,remaining{},duration{},reportTicks{};
    Store origin{};
    Finding result{};
    bool active() const { return remaining>0; }
    bool operator==(const Care&) const = default;
    void begin(Use use,const infantry::Patient& p,const Inventory& kit,int helper=Store::player) {
        *this={};
        current=use;
        duration=use.action==Action::response ? 80 : 160;
        for(auto proc:treatments()) if(proc.action==use.action) {
            wound=p.candidate(use.target.site,use.action);
            supply=supplyFor(kit,use.target.host,proc.supply,helper);
            if(supply<0 || wound<0) {*this={};return;}
            origin=kit.where(supply);
            duration=proc.ticks+kit.access(origin);
        }
        remaining=duration;
    }
};
} // namespace top::range
