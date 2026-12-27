// Local focus and CrewStep share connection rules. Store endpoint IDs only,
// leaving constraints and their lifetime entirely to the physics adapter.
#pragma once
#include "vehicle_service.hpp"
namespace top::range {
inline int recoverySocket(const Truck& v,Vec at) {
    float nearest=1.35f;
    int slot=-1;
    for(int i=0;i<int(v.spec().service.points.size());++i) {
        float d=infantry::length(v.attachment(i)-at);
        if(d<nearest) {nearest=d;slot=i;}
    }
    return slot;
}
inline bool deckFits(const Truck& carrier,const Truck& cargo) {
    auto& deck=carrier.spec().service;
    auto p=carrier.local(cargo.body.pose.o);
    return deck.deckKg>=cargo.mass && std::abs(p.x)+cargo.spec().halfWidth<=deck.deckWidth*.5f &&
        std::abs(p.z)+cargo.spec().halfLength<=deck.deckLength*.5f &&
        std::abs(p.y-deck.deckHeight)<.75f && cargo.speed()<.25f && carrier.speed()<.25f &&
        std::abs(infantry::dot(cargo.body.pose.z,carrier.body.pose.z))>.98f && cargo.tow<0;
}
inline Options recoveryOptions(const VehiclePhysics& fleet,const Truck& v,int host,const Hit& hit,Vec point) {
    Options o;
    if(!v.spec().service.enabled || hit.distance<0) return o;
    auto& line=v.service.line;
    auto* held=fleet.carriedLine(host);
    o.target.host=v.host;
    if(held && !hit.vehicleHost && hit.object<0 && !hit.body && held==&v) {
        o.add(Action::attachAnchor);
        return o;
    }
    if(hit.vehicleHost!=v.host) return o;
    int n=recoverySocket(v,point);
    if(held) {
        if(held==&v) o.add(Action::unhook);
        else if((n>=0 || hit.vehiclePart<=-2) && v.speed()<.25f) {
            o.add(Action::hook);
            if(n>=0 && !v.missing(v.spec().service.points[n].part)) {
                o.add(Action::towBar);
                if(deckFits(*held,v)) o.add(Action::secureLoad);
            }
        }
    } else if(line.point>=0) {
        if(line.porter) return o;
        o.add(line.secured?Action::releaseLoad:Action::unhook);
        if(!line.secured && !line.bar && v.spec().service.points[line.point].pull>0) {
            o.add(Action::reel);
            o.add(Action::payOut);
        }
    } else if(n>=0 && v.speed()<.25f && !v.service.job.actor) o.add(Action::takeCable);
    return o;
}
inline void recoveryUse(VehiclePhysics& fleet,Truck& v,int host,const Hit& hit,Vec point,Action a,const Sight& sight) {
    auto choices=recoveryOptions(fleet,v,host,hit,point);
    if(choices.index(a)<0) return;
    auto& l=v.service.line;
    if(a==Action::takeCable) {
        l.point=recoverySocket(v,point);
        l.porter=host;
        l.fixed=point;
    } else if(a==Action::unhook || a==Action::releaseLoad) l={};
    else if(a==Action::reel) l.reeling=!l.reeling;
    else if(a==Action::payOut) {l.reeling=false;l.length=std::min(l.length+1,v.spec().service.points[l.point].length);}
    else {
        auto* owner=fleet.carriedLine(host);
        if(!owner) return;
        auto& c=fleet.find(owner->host)->service.line;
        bool fixed=a==Action::attachAnchor;
        int n=hit.vehiclePart<=-2?hit.vehiclePart:recoverySocket(v,point);
        if(!fixed) {
            for(size_t i=0;i<fleet.size();++i) {
                auto& other=fleet.at(i).service.line;
                if(other.target==v.host && other.socket==n) return;
            }
            point=n>=0?v.attachment(n):v.sectionFrame(-2-n).o;
            if((c.point>=0 && owner->missing(owner->spec().service.points[c.point].part)) && a==Action::secureLoad) return;
        }
        auto start=owner->attachment(c.point);
        float d=infantry::length(point-start);
        if(d<.25f || d>owner->spec().service.points[c.point].length ||
           sight.trace(start,infantry::unit(point-start),d-.12f,.05f)>=0) return;
        c.porter=0;c.target=fixed?0:v.host;c.socket=fixed?-1:n;c.fixed=point;
        c.length=d;c.bar=a==Action::towBar;c.secured=a==Action::secureLoad;
    }
}
}
