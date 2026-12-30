// CrewStep and the local selector call the same permission checks. Inventory
// owns tools and expendables. Jobs live on the target so only one worker can
// commit a change. A stopped job retains its progress but releases its worker.
#pragma once
#include "vehicle.hpp"
#include "inventory.hpp"
#include "queries.hpp"

namespace top::range {
inline Vec servicePoint(const Truck& v,int i) {
    if(i>=3 && i<v.panelSlot(0)) return v.body.pose.point(v.spec().mounts[i-3]);
    if(i==0) return v.body.pose.o;
    return v.body.pose.point(v.spec().damage.zones.at(i).centre);
}
inline bool nearService(const Truck& v,Vec p,float reach) {
    auto q=v.local(p);
    return std::abs(q.x)<v.spec().halfWidth+reach && std::abs(q.z)<v.spec().halfLength+reach && std::abs(q.y)<reach+1;
}
struct ServiceAccess {
    const VehiclePhysics& fleet;
    const Inventory& kit;
    const Truck& v;
    int host;
    const ServiceProfile& policy() const {return v.spec().service;}
    bool has(Tool tool) const {return kit.serviceTool(host,unsigned(tool))>=0;}
    bool site() const {
        auto delta=v.body.pose.o-policy().site;
        return policy().siteRadius>0 && length2(delta.x,delta.z)<=policy().siteRadius*policy().siteRadius;
    }
    const Truck* source(Action action) const {
        for(size_t i=0;i<fleet.size();++i) {
            auto& s=fleet.at(i);
            auto& a=s.spec().service;
            if(!a.enabled || s.speed()>.25f || !nearService(v,s.body.pose.o,a.radius)) continue;
            if(action==Action::refuel && s.service.fuel>0) return &s;
            if(action==Action::recharge && s.service.charge>0) return &s;
            if(action==Action::resupply && s.service.supply>=1) return &s;
            if(action==Action::foam && s.service.foam>0) return &s;
            if(action==Action::putOut && s.service.foam>=1) return &s;
            if(action==Action::patch && s.service.kits>0) return &s;
            if(action==Action::fieldRepair && a.level>=2) return &s;
            if(action==Action::rebuild && a.level==3) return &s;
        }
        return nullptr;
    }
    int focus(const Hit& hit,Vec at) const {
        if(v.service.offered>=0) return v.service.offered;
        int part=hit.vehiclePart;
        if(part<=-2 && size_t(-2-part)<v.sections.size() && nearService(v,at,1.5f)) part=-2-part;
        if(part<0 || v.sections.empty()) return -1;
        // A missing wheel no longer has a ray target. Select its empty mount
        // through the adjacent chassis. Interior faults can be reached here too.
        if(part==0) {
            float best=1.55f;
            for(int i=1;i<int(v.sections.size());++i) {
                if(!needs(i)) continue;
                float d=infantry::length(servicePoint(v,i)-at);
                if(d<best) {best=d;part=i;}
            }
        }
        if(v.missing(part)) return v.loose[v.sections[part].detached].root;
        return part;
    }
    bool needs(int i) const {
        auto& s=v.sections[i];
        return v.missing(i) || s.fire>0 || v.condition[i]<1 || s.bond<1 || s.dent>0;
    }
    bool allowed(Action action,int i) const {
        if(!policy().enabled || v.speed()>.25f || i<0 || size_t(i)>=policy().parts.size()) return false;
        auto& z=v.spec().damage.zones[i];
        auto& s=v.sections[i];
        auto& rule=policy().parts[i];
        if(action==Action::configure) return policy().foldSeat>=0 && !v.occupants[policy().foldSeat] &&
            v.cargo<0 && v.park && (site() || source(Action::rebuild));
        if(action==Action::inspectVehicle) return true;
        if(action==Action::putOut) return s.fire>0 && (has(Tool::extinguisher) || source(action));
        if(s.fire>0) return false;
        if(!policy().proximity && action==Action::refuel && i!=2 && i!=0) return false;
        if(!policy().proximity && action==Action::recharge && i!=0 && i!=v.spec().damage.battery) return false;
        if(action==Action::refuel) return !v.missing(2) && v.fuel<v.spec().fuelLitres && source(action);
        if(action==Action::recharge) return v.chargeAh<v.spec().capacityAh && source(action);
        if(action==Action::foam) return v.suppressant<v.spec().damage.suppression && source(action);
        if(action==Action::resupply) return z.kind=="ammunition" && !v.missing(i) && s.resource<z.capacity && source(action);
        if(!needs(i) || (policy().qualified && !has(Tool::mechanic))) return false;
        if(policy().materials && !has(Tool::materials) && !source(Action::patch)) return false;
        if(v.missing(i)) {
            if(v.service.line.point>=0) return false;
            for(size_t k=0;k<fleet.size();++k) if(fleet.at(k).service.line.target==v.host) return false;
            for(auto& section:v.sections) if(section.detached==s.detached && section.fire>0) return false;
        }
        if(v.missing(i) && (v.loose[s.detached].root!=i || (z.parent>=0 && v.missing(z.parent)))) return false;
        if(action==Action::patch)
            return !v.missing(i) && v.condition[i]<rule.basic && (has(Tool::toolkit) || has(Tool::field) || v.spec().service.level>=1);
        if(action==Action::fieldRepair) {
            if(!has(Tool::field) && !source(action)) return false;
            if(v.missing(i)) return policy().mobileRebuild || (rule.replace && (has(Tool::jack) || source(action)));
            return v.condition[i]<rule.field;
        }
        return action==Action::rebuild && (site() || source(action));
    }
    float duration(Action a,int i) const {
        float base=a==Action::patch?policy().parts[i].seconds:a==Action::fieldRepair?policy().fieldSeconds:
            a==Action::rebuild?policy().shopSeconds:a==Action::putOut?4.f:20.f;
        return base*policy().scale;
    }
    void offer(Options& o,int i) const {
        if(i<0 || !policy().enabled || v.speed()>.25f) return;
        auto& state=v.service;
        if(state.job.actor) {
            if(state.job.actor==host) {
                o.add(Action::stopWork);
                o.detail=std::to_string(int(100*state.job.elapsed/state.job.duration))+"%";
            }
            return;
        }
        for(Action a:{Action::putOut,Action::inspectVehicle,Action::patch,Action::fieldRepair,Action::rebuild,
                      Action::refuel,Action::recharge,Action::resupply,Action::foam,Action::configure})
            if(state.offered>=0 ? (state.mask & (1u<<(int(a)-int(Action::inspectVehicle))))!=0:allowed(a,i)) o.add(a);
        o.detail=v.spec().damage.zones[i].id;
        if(state.observer==host && state.inspected==i && state.reportTicks)
            o.detail+=v.missing(i)?" missing":v.sections[i].fire>0?" burning":v.condition[i]<=0?" failed":
                      v.condition[i]<.5f?" severe damage":needs(i)?" damaged":" intact";
    }
};
inline void requestWork(Truck& v,const ServiceAccess& access,Action a,int i) {
    auto& state=v.service;
    auto& job=state.job;
    if(a==Action::stopWork && job.actor==access.host) {job.actor=0;return;}
    if(job.actor || !access.allowed(a,i)) return;
    for(size_t k=0;k<access.fleet.size();++k) {
        auto& other=access.fleet.at(k).service;
        if(other.job.actor==access.host || other.line.porter==access.host) return;
    }
    if(a==Action::inspectVehicle) {
        state.inspected=i;state.reportTicks=600;state.observer=access.host;
        return;
    }
    if(job.action!=a || job.part!=i) job={0,i,a,0,access.duration(a,i)};
    job.actor=access.host;
}
// Revalidate before touching stock. A worker never owns a reserved copy.
inline void completeWork(VehiclePhysics& fleet,Truck& v,Inventory& kit,const ServiceAccess& access) {
    auto j=v.service.job;
    int i=j.part;
    auto a=j.action;
    if(!access.allowed(a,i)) return;
    auto& s=v.sections[i];
    auto& p=access.policy();
    if(a==Action::configure) {
        // A single reversible change after rechecking the occupants and load.
        v.service.cargoLayout=!v.service.cargoLayout;
    } else if(a==Action::putOut) {
        if(!access.has(Tool::extinguisher)) fleet.find(access.source(a)->host)->service.foam-=1;
        s.fire=0;
    } else if(a>=Action::refuel && a<=Action::foam) {
        auto& bank=fleet.find(access.source(a)->host)->service;
        auto transfer=[](auto& dest,float max,float& stock) {
            auto amount=std::min(double(stock),double(max)-dest);
            dest+=amount;
            stock=std::max(0.f,stock-float(amount));
        };
        if(a==Action::refuel) transfer(v.fuel,v.spec().fuelLitres,bank.fuel);
        if(a==Action::recharge) transfer(v.chargeAh,v.spec().capacityAh,bank.charge);
        if(a==Action::foam) transfer(v.suppressant,v.spec().damage.suppression,bank.foam);
        if(a==Action::resupply) {transfer(s.resource,v.spec().damage.zones[i].capacity,bank.supply);s.spent=false;}
    } else {
        if(p.materials && !kit.useMaterial(j.actor,unsigned(Tool::materials))) --fleet.find(access.source(Action::patch)->host)->service.kits;
        auto& b=p.parts[i];
        float cap=a==Action::patch?b.basic:a==Action::fieldRepair?b.field:1;
        v.condition[i]=std::max(v.condition[i],cap);
        if(a==Action::rebuild || v.missing(i)) {s.bond=1;s.dent=0;}
        if(v.missing(i)) {
            const int removed=s.detached;
            v.loose.erase(v.loose.begin()+removed);
            for(auto& section:v.sections) {
                if(section.detached==removed) section.detached=-1;
                else if(section.detached>removed) --section.detached;
            }
            // A reconstructed tank is empty. Recovery never creates fuel.
            if(i==2) s.resource=0;
        }
    }
    v.weigh(v.loads,v.freightKg,v.walkingKg,v.walkingCentre*v.walkingKg);
    v.service.job={};
}
inline void advanceWork(VehiclePhysics& fleet,Truck& v,Inventory& kit,const CharacterMotion& m,bool interrupted) {
    auto& j=v.service.job;
    if(!j.actor) return;
    ServiceAccess access{fleet,kit,v,j.actor};
    if(interrupted || !m.physical.hands() || !m.physical.conscious || m.occupied() ||
       !nearService(v,m.feet,access.policy().reach) || !access.allowed(j.action,j.part)) {
        j.actor=0;
        return;
    }
    auto speed=v.spec().curve(sim::repair);
    j.elapsed+=speed?.01f*(*speed)(j.elapsed/j.duration):.01f;
    if(j.elapsed>=j.duration) completeWork(fleet,v,kit,access);
}
}
