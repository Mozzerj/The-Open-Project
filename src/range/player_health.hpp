#pragma once
#include "care.hpp"
#include "player_pose.hpp"

namespace top::range {
// The first-person rig uses camera coordinates and indexes the player's
// right side last. The shared anatomical rig indexes the left side last.
inline infantry::Body playerBody(const Player& p,const World& world,const Inventory& kit) {
    using namespace infantry;
    Body body{};
    body.host=Store::player;
    body.kit=Kit::read(kit,Store::player);
    if(!p.armed) { body.kit.rifle=-1; body.kit.seated=false; }
    auto hands=handling(p,0,kit.fittings());
    auto& pose=body.joints;
    pose=bodyPose(p,hands,world);
    pose.weapon=hands.rifle;
    pose.head=Frame{};
    auto vector=[&](Vec v){ return p.viewRight()*v.x+p.viewUp()*v.y+p.look()*v.z; };
    auto convert=[&](Frame& f){
        f={p.camera()+vector(f.o),vector(f.x)*(-1),vector(f.y),vector(f.z)};
    };
    for(auto* f:{&pose.head,&pose.chest,&pose.pelvis,&pose.weapon}) convert(*f);
    for(auto* pair:{&pose.thigh,&pose.shin,&pose.boot,&pose.sleeve,&pose.forearm,&pose.hand}) {
        std::swap((*pair)[0],(*pair)[1]);
        for(auto& f:*pair) convert(f);
    }
    return body;
}
inline bool canReach(const infantry::Physiology& v,Site site) {
    bool left=v.arm[1]>=.25f,right=v.arm[0]>=.25f;
    return v.awake() && ((left && site!=Site::leftArm) || (right && site!=Site::rightArm));
}
inline Options careOptions(const infantry::Patient& patient,const Inventory& kit,int host,Site site,
                           const infantry::Physiology& helper) {
    Options out;
    bool self=host==Store::player;
    if(site<Site::head || site>Site::rightLeg || patient.wounds.empty() ||
       patient.vitals.life==infantry::Life::dead || !helper.awake()) return out;
    if(self && std::none_of(patient.wounds.begin(),patient.wounds.end(),
                           [site](const auto& wound){return infantry::siteOf(wound)==site;})) return out;
    out.target={host,site};
    bool reachable=canReach(helper,self ? site : Site::none);
    if(reachable) for(auto proc:procedures) {
        if(patient.candidate(site,proc.action)>=0 && supplyFor(kit,host,proc.supply)>=0)
            out.add(proc.action);
    }
    out.add(Action::examine);
    if(!self && site==Site::head) out.add(Action::response);
    if(reachable && (site==Site::head || site==Site::leftArm || site==Site::rightArm)) out.add(Action::pulse);
    if(site==Site::torso) out.add(Action::breathing);
    return out;
}
} // namespace top::range
