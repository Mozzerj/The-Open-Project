// crew.hpp uses this file to offer reachable doors, hatches and seats to any character.
// It uses queries.hpp to compare terrain, body, vehicle and object intersections.
#pragma once
#include "queries.hpp"

namespace top::range {
// Portals 0/1 are the left/right side entries. 2/3 are the front hatches.
inline Vec landing(int portal) {
    float side=portal%2 ? -1.f : 1.f;
    return portal<2 ? Vec{side*.78f,.04f,.21f} : Vec{side*.48f,.04f,1.56f};
}
inline Action stationAction(Station seat) {
    switch(seat) {
    case Station::driver: return Action::drive;
    case Station::commander: return Action::commander;
    case Station::gunner: return Action::gunner;
    default: return Action::ride;
    }
}
inline float vehicleYaw(const Truck& v) {
    return std::atan2(v.body.pose.z.x,-v.body.pose.z.z);
}
inline bool floorSpace(Vec p,const VehicleSpec& spec) {
    if(std::abs(p.x)>spec.aisleHalf || p.z<spec.aisleRear || p.z>spec.aisleFront) return false;
    for(int i=0;i<spec.capacity;++i) {
        auto d=p-spec.seats[i];
        if(std::abs(d.x)<.365f && std::abs(d.z)<.348f) return false;
    }
    return true;
}
inline Options cabinOptions(const Truck& v,const CharacterMotion& m,const Hit& hit,Vec* anchor) {
    Options o;
    o.target.host=v.host;
    if(!m.physical.conscious || m.boarding.portal>=0) return o;
    if(m.seated) {
        if(m.physical.stand() && (m.deck!=v.spec().seats[0] || v.speed()<.6f)) o.add(Action::standUp);
        if(m.physical.hands() && m.deck.z>1.9f) {
            int panel=(m.deck.x>0 ? 0 : panelsPerSide)+visionCover;
            if(v.usablePanel(panel) && !v.panels[panel].moving())
                o.add(v.panels[panel].opened ? Action::closeShield : Action::openShield);
        }
        return o;
    }
    if(!m.physical.hands() || !m.physical.stand() || (!m.cabin &&
       (m.occupied() || !m.grounded || m.crossing.active() || m.stumble || v.speed()>.6f))) return o;
    Vec eye=m.camera(),gaze=m.gaze(),local=v.local(eye);
    float best=1.6f;
    int seat=-1,portal=-1;
    auto aim=[&](Vec p,float radius,float reach) {
        Vec q=v.body.pose.point(p),d=q-eye;
        float depth=infantry::dot(d,gaze);
        if(depth<.08f || depth>reach || (hit.distance>=0 && hit.distance+.19f<depth)) return false;
        float error=infantry::length(d-gaze*depth)/radius;
        float score=error+.09f*depth;
        if(error>1 || score>=best) return false;
        best=score;
        if(anchor) *anchor=q;
        return true;
    };
    if(m.cabin) for(int i=0;i<v.spec().capacity;++i) {
        Vec p=v.spec().seats[i];
        if(!v.seatEnabled(i) || v.occupants[i] || length2(local.x-p.x,local.z-p.z)>.94f*.94f) continue;
        if(aim(p-Vec{0,.36f,0},.34f,1.15f)) seat=i;
    }
    for(int i=0;i<4;++i) {
        float s=i%2 ? -1.f : 1.f;
        if(local.x*s<.08f || v.climbing[i]) continue;
        Vec target=i<2 ? Vec{s*1.27f,.80f,.21f} : Vec{s*.50f,1.18f,2.03f};
        if(!m.cabin) {
            if(std::abs(local.x)<1.4f || std::abs(local.z-target.z)>.96f) continue;
            target.x=s*1.33f;
            if(i>=2) target.y=1.03f;
        } else if(infantry::length(m.deck-landing(i))>.75f) continue;
        if(aim(target,i<2 ? .46f : .35f,m.cabin ? 1.25f : 1.7f)) portal=i;
    }
    if(portal>=0) {
        o.target.mount=portal;
        int base=(portal%2)*panelsPerSide;
        auto& upper=v.panels[base];
        auto& lower=v.panels[base+1];
        auto& roof=v.panels[base+2];
        auto climb=m.cabin ? Action::climbOut : Action::climbIn;
        bool safe=v.speed()<.6f && v.body.pose.y.y>.7f;
        if(portal>=2) {
            if(roof.moving()) return o;
            if(roof.opened && safe && !v.occupants[portal-2]) o.add(climb);
            if(v.usablePanel(base+2)) o.add(roof.opened ? Action::closeHatch : Action::openHatch);
        } else if(!upper.moving() && !lower.moving()) {
            if(!upper.opened) {
                if(v.usablePanel(base)) o.add(Action::swing);
            } else if(!lower.opened) {
                if(v.usablePanel(base+1)) o.add(Action::lowerStep);
                if(v.usablePanel(base)) o.add(Action::shut);
            } else {
                if(safe) o.add(climb);
                if(v.usablePanel(base+1)) o.add(Action::raiseStep);
            }
        }
    } else if(seat>=0) {
        o.target.mount=seat;
        o.add(stationAction(v.spec().role(seat)));
    }
    return o;
}
}
