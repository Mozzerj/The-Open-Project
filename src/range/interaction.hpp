// capabilities.hpp uses this file to describe target identity, sites and possible actions.
// It uses small value types so input and replay share a stable command format.
#pragma once
#include <algorithm>
#include <string>
#include <array>
#include <cstdint>

namespace top::range {
enum class Site : std::uint8_t { none,head,torso,leftArm,rightArm,leftLeg,rightLeg };
enum class Action : std::uint8_t {
    none,equipment,examine,response,pulse,breathing,dress,pressure,tourniquet,splint,seal,
    open,close,locked,grab,carry,drag,place,drop,toss,release,
    dragPerson,liftPerson,setDown,acceptHelp,refuseHelp,drive,ride,leave,loadCase,unloadCase,
    swing,shut,lowerStep,raiseStep,openHatch,closeHatch,climbIn,climbOut,
    commander,gunner,standUp,openShield,closeShield,requestDrive,grantDrive,takeDrive,
    inspectVehicle,patch,fieldRepair,rebuild,putOut,refuel,recharge,resupply,foam,
    stopWork,takeCable,hook,attachAnchor,reel,payOut,unhook,towBar,secureLoad,releaseLoad,configure,stopEngine,panelSwitch,count
};
struct Target {
    int host{};
    Site site{};
    int mount=-1;
    bool operator==(const Target&) const = default;
};
struct Use {
    Target target{};
    Action action{};
    std::uint64_t revision{};
    bool operator==(const Use&) const = default;
};
struct Options {
    Target target{};
    std::array<Action,int(Action::count)> entries{};
    int size{};
    std::string detail{};
    void add(Action a) { entries.at(size++)=a; }
    int index(Action a) const {
        for(int i=0;i<size;++i) if(entries[i]==a) return i;
        return -1;
    }
};

// Local selection is by action identity, not by index in a changing list.
struct Selector {
    Options options;
    int selected{},remainder{};
    bool busy{};
    float slide{};
    std::uint64_t revision{};
    Action relative(int offset) const {
        if(!options.size || (offset && (busy || options.size==1))) return Action::none;
        return options.entries[(selected+options.size+offset%options.size)%options.size];
    }
    void advance(float seconds) {
        slide-=std::clamp(slide,-seconds*8.f,seconds*8.f);
    }
    Action action() const { return options.entries[selected]; }
    Use request() const { return {options.target,action(),revision}; }
    void sync(Options next,std::uint64_t version,bool working=false) {
        int keep=next.target==options.target ? next.index(action()) : -1;
        if(keep<0 || working || next.size<2 || next.entries!=options.entries) {
            remainder=0;
            slide=0;
        }
        selected=keep<0 ? 0 : keep;
        options=next;
        revision=version;
        busy=working;
    }
    void wheel(int delta) {
        if(busy || options.size<2) return;
        remainder+=delta;
        int steps=(remainder/120)%options.size;
        remainder%=120;
        selected=(selected+options.size-steps)%options.size;
        slide=std::clamp(slide-steps,-1.f,1.f);
    }
};
} // namespace top::range
