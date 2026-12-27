// RangeState calls this on the mission clock. Only active patches advance.
// Existing vehicle sections still own fuel, damage, suppression and separation.
#pragma once
#include "air_transport.hpp"
#include "contacts.hpp"
namespace top::range {
inline bool ignite(AirState& air,Vec p,const AirProfiles& rules,int generation=0,int object=-1) {
    if(!rules.enabled) return false;
    auto withinIgnitionRadius=[&](Vec q){return infantry::length(q-p)<.45f;};
    for(auto& f:air.fires) if((object>=0 && f.object==object) || withinIgnitionRadius(f.p)) return false;
    if(std::any_of(air.scars.begin(),air.scars.end(),withinIgnitionRadius)) return false;
    if(air.fires.size()>=AirState::fireLimit || air.scars.size()+air.fires.size()>=AirState::scarLimit) {
        ++air.rejected;
        return false;
    }
    air.fires.push_back({p,rules.fuel,.25f,0,generation,object});
    return true;
}
inline void suppress(AirState& air,Vec p,float radius) {
    for(auto& b:air.fires) if(infantry::length(p-b.p)<=radius) {b.fuel=0;b.heat*=.2f;}
}
// Use the existing seasonal snow channel so snowfall can cover a thawed
// patch. Write only changed samples before the normal terrain publication.
inline void thaw(Soil& soil,const Burn& f,const AirProfiles& rules) {
    if(!soil.weather.layout || !rules.melt || !(soil.area.contains(f.p.x,f.p.z) || (soil.regional() && soil.area.surveyed(f.p.x,f.p.z))) ||
       std::abs(f.p.y-soil.ground(f.p.x,f.p.z))>rules.size) return;
    int mm=int(std::round(rules.melt*f.heat));
    if(!mm || soil.weather.at(f.p.x,f.p.z).snow<=0) return;
    int radius=std::clamp(int(5*rules.size),1,10);
    for(int z=-radius;z<=radius;++z) for(int x=-radius;x<=radius;++x) {
        if(x*x+z*z>radius*radius) continue;
        Vec p=f.p+Vec{x*.1f,0,z*.1f};
        int i=int(std::round((p.x-soil.area.x)*10)),j=int(std::round((p.z-soil.area.z)*10));
        if(!soil.interior(i,j) && !(soil.regional() && soil.area.surveyed(p.x,p.z))) continue;
        auto n=soil.sample(p);
        float depth=soil.weather.at(p.x,p.z).snow*soil.weather.layout->snowRatio;
        if(soil.regional()) {
            auto& m=*soil.area.map;
            float u=p.x+m.originX,v=p.z+m.originZ;
            depth*=m.loose(u,v,m.routes.at(u,v));
        }
        int limit=std::min(4000,int(depth));
        if(n.snow>=limit) continue;
        n.snow=std::min(limit,n.snow+mm);
        soil.deposit(i,j,n);
    }
}
template<class Fleet>
void environment(Contacts& log,const Queries& q,Fleet& fleet,Soil& soil) {
    const auto& rules=assets().emitters.air;
    if(!rules.enabled || log.tick%10) return;
    auto& air=log.air;
    auto tick=log.tick-10;
    if(!air.clouds.empty()) transport(air,q,rules);
    for(auto& src:rules.releases) {
        auto age=tick-src.tick;
        if(age< -9 || age>=src.duration) continue;
        if(src.kind==Medium::fire) {
            if(age<=0) ignite(air,src.point,rules);
        } else if((age+9)%rules.interval<10) air.emit(src.point,src.kind,rules);
    }
    bool emit=tick%rules.interval==0;
    auto spread=[&](Vec p,int generation) {
        if(!rules.spread || (!rules.wide && generation)) return;
        auto wind=airWind(q.world,p);
        auto blocked=[&](Vec to){
            auto d=to-p;
            float len=infantry::length(d);
            return len>.15f && q.geometry.trace(p,d*(1/len),len-.08f,.03f)>=0;
        };
        for(size_t i=0;i<q.objects.size();++i) {
            auto& o=q.objects[i];
            if(!rules.fuels[int(o.skin)]) continue;
            if(infantry::length(o.center-p)<=rules.distance && !blocked(o.center))
                ignite(air,o.center,rules,generation+1,int(i));
        }
        if(!soil.area.enabled()) return;
        for(Vec d:{Vec{1,0,0},Vec{-1,0,0},Vec{0,0,1},Vec{0,0,-1}}) {
            Vec at=p+d*rules.distance;
            if(!soil.area.contains(at.x,at.z) && !soil.area.surveyed(at.x,at.z)) continue;
            at.y=soil.ground(at.x,at.z)+.1f;
            if(std::abs(at.y-p.y)>rules.distance || infantry::dot(wind,d)+at.y-p.y< -1) continue;
            if(!rules.fuels[int(soil.impactSkin(at,assets().emitters.impacts))] ||
               soil.profile(at).moisture>=rules.wet || blocked(at)) continue;
            ignite(air,at,rules,generation+1);
        }
    };
    log.hotParts.clear();
    for(size_t j=0;j<fleet.size();++j) {
        auto& v=fleet.at(j);
        for(int i=0;i<int(v.sections.size());++i) if(float fire=v.sections[i].fire) {
            auto p=v.impactFrame(i).o;
            log.hotParts.push_back({p,fire});
            if(!emit) continue;
            air.emit(p+Vec{0,.35f,0},Medium::soot,rules,fire);
            if(fire>.6f) spread(p,0);
        }
    }
    for(size_t i=0,count=air.fires.size();i<count;++i) {
        auto& f=air.fires[i];
        if(f.object>=0 && size_t(f.object)<q.objects.size()) f.p=q.objects[f.object].center;
        if(!f.fuel) {f.heat=std::max(0.f,f.heat-.1f*rules.cool);continue;}
        float rain=0;
        if(soil.weather.layout) rain=soil.weather.air(f.p.x,f.p.z).precip;
        f.age+=.1f;
        f.fuel=std::max(0.f,f.fuel-.1f*rules.burn);
        f.heat=std::clamp(f.heat+.1f*(rules.heat-f.heat-.08f*rain),0.f,5.f);
        if(!f.heat) f.fuel=0;
        if(tick%100==0 && f.heat>0) thaw(soil,f,rules);
        if(!f.fuel && f.heat) air.scars.push_back(f.p);
        if(emit && f.heat>0) air.emit(f.p+Vec{0,.24f,0},Medium::soot,rules,f.heat);
        if(f.age>=rules.ignition && f.age-.1f<rules.ignition && f.heat>.3f) {
            // Propagation can grow the vector. Copy the source before appending.
            if(rules.spread && (rules.wide || !f.generation)) {
                for(size_t j=0;j<fleet.size();++j) {
                    auto& v=fleet.at(j);
                    for(int k=0;k<int(v.sections.size());++k) {
                        auto& part=v.sections[k];
                        auto& zone=v.spec().damage.zones[k];
                        if(!zone.ignition || part.spent || part.fire || f.heat<zone.ignition) continue;
                        Vec d=v.impactFrame(k).o-f.p;
                        float len=infantry::length(d);
                        if(len<=rules.distance && (len<.1f || q.geometry.trace(f.p,d*(1/len),len-.05f,.03f)<0))
                            part.fire=1;
                    }
                }
            }
            spread(f.p,f.generation);
        }
    }
    std::erase_if(air.fires,[](auto& b){return b.fuel<=0 && b.heat<=0;});
}
}
