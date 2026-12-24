#pragma once
#include <array>
#include <cstdint>

namespace top::range {
enum class Site : std::uint8_t { none,head,torso,leftArm,rightArm,leftLeg,rightLeg };
enum class Action : std::uint8_t {
    none,equipment,examine,response,pulse,breathing,dress,pressure,tourniquet,splint,seal,count
};
struct Target {
    int host{};
    Site site{};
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
    std::uint64_t revision{};
    Action action() const { return options.entries[selected]; }
    Use request() const { return {options.target,action(),revision}; }
    void sync(Options next,std::uint64_t version,bool working=false) {
        int keep=next.target==options.target ? next.index(action()) : -1;
        if(keep<0 || working || next.size<2) remainder=0;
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
    }
};
} // namespace top::range
