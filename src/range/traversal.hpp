// world.hpp uses this file to resolve steps, obstacles and supported climbing paths.
// It uses player.hpp to collect character commands and equipment-dependent movement state.
#pragma once
#include "player.hpp"

namespace top::range {
// Query collision geometry only on a request. A proposal stores contacts
// in world coordinates for the static geometry supported by Ridge.
template<class Level>
bool passage(const Level& world,const CharacterMotion& p,Vec at,float eye,std::span<const Box> people) {
    if(at.y+.001f<world.terrain.ground(at.x,at.z) || !world.clear(at,eye+.14f)) return false;
    auto shape=p.clearance(at,eye);
    return shape.fits(world.solids) && shape.fits(people);
}

template<class Level>
Traversal planCrossing(const Level& world,const CharacterMotion& p,float load,std::span<const Box> people={}) {
    if(!p.grounded || !p.physical.stand() || p.eye<.8f || p.recovering || p.crossing.active()) return {};
    Vec ahead=p.ahead(),side=p.lateral();
    const Box* face=nullptr;
    float approachDistance=1.12f;
    for(auto& b:world.solids) {
        float height=b.hi.y-p.feet.y;
        if(height<=.22f || b.lo.y>p.feet.y+.72f) continue;
        float distance=boxEntry(b,{p.feet.x,b.lo.y,p.feet.z},ahead,approachDistance);
        if(distance>=0 && distance<approachDistance) { approachDistance=distance; face=&b; }
    }
    if(!face) {
        // Deliberate descent from the lip of a solid ledge. Require
        // real support at the start, enough reach, and a clear floor.
        if(!p.physical.hands() || p.feet.y<=world.terrain.ground(p.feet.x,p.feet.z)+.22f) return {};
        Traversal down;
        down.kind=Crossing::descend;
        down.start=p.feet;
        down.initialEye=p.eye;
        down.direction=ahead;
        down.eye=1.05f;
        down.hands=1;
        down.duration=85;
        down.edge=p.feet;
        for(float d=.05f;d<=1.05f;d+=.05f) {
            auto at=p.feet+ahead*d;
            if(world.support(at,p.feet.y)<p.feet.y-.22f) break;
            down.edge=at;
        }
        down.edge=down.edge-ahead*.30f;
        down.end=down.edge+ahead*.62f;
        down.end.y=world.support(down.end,p.feet.y);
        float drop=p.feet.y-down.end.y;
        if(drop<.32f || drop>1.85f) return {};
        for(int i=0;i<=48;++i) {
            auto [at,eye]=down.sample(i/48.f);
            if(!passage(world,p,at,eye,people)) return {};
        }
        return down;
    }
    if(approachDistance<.30f) return {};
    float height=face->hi.y-p.feet.y;
    if(height>1.91f-load*.005f || height>.65f+.98f*p.physical.support()+.30f*std::min(p.physical.arm[0],p.physical.arm[1])) return {};
    Traversal t;
    t.initialEye=p.eye;
    t.start=p.feet;
    t.edge=p.feet+ahead*approachDistance;
    t.edge.y=face->hi.y;
    t.direction=ahead;
    t.hands=height<=.55f ? 0 : height<=1.16f ? 1 : 2;
    if(p.physical.hands()<t.hands) return {};
    // Both sides need a continuous lip. Reject acute approaches and
    // grazing corners instead of snapping sideways onto the nearest box.
    for(float sign:{-1.f,1.f}) {
        auto trial=t.edge+side*(sign*.22f)+ahead*.07f;
        if(trial.x<face->lo.x || trial.x>face->hi.x || trial.z<face->lo.z || trial.z>face->hi.z) return {};
    }
    auto back=t.edge+ahead*3.f;
    float reverse=boxEntry(*face,back,ahead*(-1),3);
    if(reverse<0) return {};
    float depth=3-reverse;
    t.kind=depth>=1.f ? Crossing::mount : height<=.55f ? Crossing::step : Crossing::vault;
    t.end=t.edge+ahead*(t.kind==Crossing::mount ? .51f : depth+.56f);
    if(t.kind!=Crossing::mount) {
        t.end.y=world.support(t.end,t.edge.y);
        if(t.edge.y-t.end.y>1.95f || t.end.y<p.feet.y-.60f) return {};
    }
    t.eye=p.packed ? 1.06f : .86f;
    t.duration=int(41+height*39+load*.45f+(1-p.physical.support())*40+depth*3);
    // Sample the entire arc, including the landing and a packed back.
    for(int i=0;i<=48;++i) {
        auto [at,eye]=t.sample(i/48.f);
        if(!passage(world,p,at,eye,people)) return {};
        if(eye<1.55f && !world.clear(at,1.69f)) t.kind=Crossing::window;
    }
    return t;
}
} // namespace top::range
