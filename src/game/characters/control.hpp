// Mission loading and LAN admission share these policies. The authority alone
// advances generations and checks monotonic milliseconds supplied by its clock.
#pragma once
#include <array>
#include <cstdint>
#include <limits>

namespace top::range {
struct ControlPolicy {
    int reserveSeconds=120;
    int substituteSeconds=-1; // -1 holds position, zero allows immediate mission AI
    bool emergency{},gameMaster{};
    bool operator==(const ControlPolicy&) const=default;
};
using ReturnKey=std::array<std::uint32_t,4>;
struct Claim {
    ReturnKey key{};
    std::int64_t expires{},substitute=std::numeric_limits<std::int64_t>::max();
    std::uint64_t generation{};
    int last{};
    bool occupied{};
    bool reserved(std::int64_t now) const {return !occupied && now<expires;}
    bool held(std::int64_t now) const {return reserved(now) && now<substitute;}
    bool assign(ReturnKey proof,ReturnKey next,std::int64_t now,const ControlPolicy&) {
        if(occupied || next==ReturnKey{} || (reserved(now) && key!=proof)) return false;
        key=next;
        occupied=true;
        ++generation;
        last=0;
        return true;
    }
    bool accept(std::uint64_t expected,int sequence) {
        if(!occupied || expected!=generation || sequence<=last) return false;
        last=sequence;
        return true;
    }
    void drop(std::int64_t now,const ControlPolicy& p) {
        if(!occupied) return;
        ++generation;
        occupied=false;
        expires=now+1000LL*p.reserveSeconds;
        substitute=p.substituteSeconds<0 ? expires : now+1000LL*p.substituteSeconds;
    }
};
enum class TransferMode { consent,emergency,administrator };
enum class Decision { accepted,stale,denied,ineligible,busy };
struct ControlGroup {
    int owner{};
    std::uint64_t generation{};
    bool operator==(const ControlGroup&) const=default;
    void assign(int actor) {
        if(owner!=actor) {owner=actor; ++generation;}
    }
    Decision change(std::uint64_t expected,int actor,bool eligible,bool consent,
                    TransferMode mode,const ControlPolicy& policy,bool authorised,unsigned reason) {
        if(expected!=generation) return Decision::stale;
        if(!actor || !eligible) return Decision::ineligible;
        if(mode==TransferMode::consent) {
            if(owner && !consent) return Decision::denied;
        } else if(!authorised || !reason || !(mode==TransferMode::emergency ? policy.emergency : policy.gameMaster))
            return Decision::denied;
        assign(actor);
        return Decision::accepted;
    }
};
}
