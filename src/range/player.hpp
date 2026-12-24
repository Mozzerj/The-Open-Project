#pragma once
#include "math.hpp"
#include "inventory.hpp"
#include "capabilities.hpp"

namespace top::range {
enum Keys : unsigned {
    forward=1, back=2, left=4, right=8, sprint=16, crouch=32, jump=64, reset=128,
    leanLeft=256, leanRight=512, prone=1024
};
constexpr unsigned validKeys=forward|back|left|right|sprint|crouch|jump|reset|leanLeft|leanRight|prone;
struct Input {
    unsigned keys{};
    int mx{}, my{};
    bool observing{};
    bool selectRifle{},selectOptics{},fire{},reload{};
    bool toggleFreeze{},toggleInfantry{};
    Transfer transfer{};
    bool cancelWork{},testInjury{};
    Use use{};
    bool operator==(const Input&) const = default;
};
struct Player {
    Vec feet{0,0,18}, velocity{};
    float yaw{}, pitch{-.035f}, eye=1.68f;
    bool grounded=true, observing=false;
    bool armed{};
    float aim{},kick{},lowered{};
    bool supported{},recovering{};
    bool pulling() const {
        return !physical.stand() && eye<.46f && length2(velocity.x,velocity.z)>.0001f;
    }
    float shoulderSide() const { return physical.trigger()==1 ? -1.f : 1.f; }
    float sightAlignment() const { return aim*(1-lowered); }
    static constexpr float zoom=4;
    Vec look() const {
        float v=std::cos(pitch+kick);
        return {std::sin(yaw)*v,std::sin(pitch+kick),-std::cos(yaw)*v};
    }
    float stepOffset{}, lean{};
    float stride{};
    infantry::PhysicalCapabilities physical;
    Vec gait{}; // Smoothed local movement, for the visible body only.
    Vec uprightView() const { return feet + Vec{0,eye+stepOffset,0}; }
    Vec lateral() const { return {std::cos(yaw),0,std::sin(yaw)}; }
    // The feet stay planted. The eye follows a torso arc, while the
    // player's head compensates for part of the roll.
    static constexpr float pivot=1.04f;
    static float dip(float offset) {
        return pivot-std::sqrt(pivot*pivot-offset*offset);
    }
    Vec camera() const { return uprightView()+lateral()*lean-Vec{0,dip(lean),0}; }
    Vec viewRight() const {
        Vec r=lateral(),d=look();
        Vec up{-r.z*d.y,r.z*d.x-r.x*d.z,r.x*d.y};
        float roll=lean*.61f;
        return r*std::cos(roll)-up*std::sin(roll);
    }
    Vec viewUp() const {
        Vec r=viewRight(),d=look();
        return {r.y*d.z-r.z*d.y,r.z*d.x-r.x*d.z,r.x*d.y-r.y*d.x};
    }
    bool operator==(const Player&) const = default;
};
} // namespace top::range
