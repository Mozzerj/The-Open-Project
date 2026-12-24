// animation.hpp and physiology.hpp use this file to translate physical limitations into permitted actions and movement.
// It uses interaction.hpp to describe target identity, sites and possible actions.
#pragma once
#include "interaction.hpp"
#include <cmath>

namespace top::range::infantry {
// Tick-local permissions for any controller. Anatomical index 0 is right.
// Independent of ownership, mission identity, animation and equipment.
struct Fracture {
    float proximal{},distal{},tip{};
    bool operator==(const Fracture&) const = default;
};
struct PhysicalCapabilities {
    Fracture armBend[2]{},legBend[2]{};
    bool conscious=true;
    float arm[2]{1,1},leg[2]{1,1};
    float effort{},pain{},breath{},weakness{},phase{};
    bool winded{};
    bool operator==(const PhysicalCapabilities&) const = default;
    bool grip(int i) const { return conscious && arm[i]>=.25f; }
    int hands() const { return int(grip(0))+int(grip(1)); }
    int trigger() const { return grip(0) ? 0 : grip(1) ? 1 : -1; }
    bool manipulate(bool needsBoth,bool supported) const {
        return hands()==2 || (hands()==1 && (!needsBoth || supported));
    }
    bool canReload(bool supported) const { return manipulate(true,supported); }
    float instability(bool supported) const {
        float weak=1-std::min(arm[0],arm[1]);
        float strain=pain*.37f+breath*.52f+effort*.45f+weakness*.55f;
        return (strain+weak*.65f+(hands()<2 ? .65f : 0))*(supported ? .35f : 1.f);
    }
    float sway(bool supported) const {
        return .017f*instability(supported)*std::sin(phase);
    }
    float energy() const { return 1-.19f*pain-.18f*effort-.35f*weakness; }
    bool reach(Site target) const {
        return (grip(0) && target!=Site::rightArm) || (grip(1) && target!=Site::leftArm);
    }
    float support() const { return std::min(leg[0],leg[1]); }
    bool stand() const { return conscious && weakness<.92f && support()>=.25f; }
    bool athletic() const { return stand() && !winded && weakness<.55f && support()>=.65f; }
    float pace(int bearing) const {
        if(!stand()) return 0;
        return energy()*(.45f+.55f*support())*(.65f+.35f*leg[bearing]);
    }
    float crawlSpeed() const {
        if(!crawl()) return 0;
        // No load-bearing leg means pulling the body with the arms.
        return energy()*.85f*(.22f*(arm[0]+arm[1])+.28f*(leg[0]+leg[1]));
    }
    bool crawl() const { return stand() || hands()>0; }
};
} // namespace top::range::infantry
