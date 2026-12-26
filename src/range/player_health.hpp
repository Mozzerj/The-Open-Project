// rescue.hpp uses this file to apply the common treatment and hit rules to the local character.
// It uses care.hpp to match a treatment with an accessible supply and track its duration.
#pragma once
#include "care.hpp"
#include "player_pose.hpp"

namespace top::range {
// The first-person rig uses camera coordinates and indexes the player's
// right side last. The shared anatomical rig indexes the left side last.
inline infantry::Body playerBody(const Player& p,const World& world,const Inventory& kit,float reload=0) {
    using namespace infantry;
    Body body{};
    body.host=Store::player;
    body.kit=Kit::read(kit,Store::player);
    body.joints=worldPose(p,world,reload,kit.fittings());
    return body;
}
inline bool canReach(const infantry::Physiology& v,Site site) {
    return v.capabilities().reach(site);
}
inline Options careOptions(const infantry::Patient& patient,const Inventory& kit,int host,Site site,
                           const infantry::Physiology& helper,int wearer=Store::player) {
    Options out;
    bool self=host==wearer;
    if(site<Site::head || site>Site::rightLeg || patient.wounds.empty() ||
       patient.vitals.life==infantry::Life::dead || !helper.awake()) return out;
    if(self && std::none_of(patient.wounds.begin(),patient.wounds.end(),
                           [site](const auto& wound){return infantry::siteOf(wound)==site;})) return out;
    out.target={host,site};
    bool reachable=canReach(helper,self ? site : Site::none);
    if(reachable) for(auto proc:treatments()) {
        if(patient.candidate(site,proc.action)>=0 && supplyFor(kit,host,proc.supply,wearer)>=0)
            out.add(proc.action);
    }
    out.add(Action::examine);
    if(!self && site==Site::head) out.add(Action::response);
    if(reachable && (site==Site::head || site==Site::leftArm || site==Site::rightArm)) out.add(Action::pulse);
    if(site==Site::torso) out.add(Action::breathing);
    return out;
}
} // namespace top::range
