// Contacts owns the authoritative sparse atmosphere. Visibility, sensors and
// rendering integrate the same compact parabolic kernels in world metres.
#pragma once
#include "air_profiles.hpp"
#include <algorithm>
#include <cstdint>
namespace top::range {
struct Cloud {
    Vec p{},radius{};
    float extinction{},age{};
    Medium kind{};
    bool operator==(const Cloud&) const = default;
    Vec scaled(Vec a) const { return {a.x/radius.x,a.y/radius.y,a.z/radius.z}; }
    float density(Vec at) const {
        auto q=scaled(at-p);
        return extinction*saturate(1-infantry::dot(q,q));
    }
    float column(Vec a,Vec dir,float distance) const {
        Vec q=scaled(a-p),d=scaled(dir);
        float k=infantry::length(d);
        float mid=-infantry::dot(q,d)/k;
        auto perpendicular=q+d*(mid/k);
        float h=1-infantry::dot(perpendicular,perpendicular);
        if(h<=0) return 0;
        float span=std::sqrt(h);
        float lo=std::max(-span,-mid),hi=std::min(span,distance*k-mid);
        if(lo>=hi) return 0;
        return extinction*(hi-lo)*(h-(hi*hi+lo*hi+lo*lo)/3)/k;
    }
};
struct Burn {
    Vec p{};
    float fuel{},heat{},age{};
    int generation{},object=-1;
    bool operator==(const Burn&) const = default;
};
struct AirState {
    static constexpr size_t limit=256,fireLimit=128,scarLimit=8192;
    std::vector<Cloud> clouds;
    std::vector<Burn> fires;
    std::vector<Vec> scars;
    unsigned rejected{};
    bool operator==(const AirState&) const = default;
    float transmission(Vec a,Vec b,float response) const {
        if(clouds.empty() || !response) return 1;
        Vec d=b-a;
        float length=infantry::length(d);
        if(length<.0001f) return 1;
        d=d*(1/length);
        float depth=0;
        for(auto& c:clouds) {
            auto q=c.p-a;
            float t=std::clamp(infantry::dot(d,q),0.f,length);
            auto delta=q-d*t;
            float r=std::max({c.radius.x,c.radius.y,c.radius.z});
            if(infantry::dot(delta,delta)<=r*r) depth+=c.column(a,d,length);
        }
        return std::exp(-depth*response);
    }
    float concentration(Vec p) const {
        float value=0;
        for(auto& c:clouds) value+=c.density(p);
        return value;
    }
    float warmth(Vec p) const {
        float value=0;
        for(auto& b:fires) {auto v=p-b.p; value+=b.heat/(1+infantry::dot(v,v));}
        return value;
    }
    template<class Fleet>
    float warmth(Vec p,const Fleet* fleet) const {
        float value=warmth(p);
        if(fleet) for(size_t j=0;j<fleet->size();++j) {
            auto& v=fleet->at(j);
            for(int i=0;i<int(v.sections.size());++i) if(v.sections[i].fire>0) {
                auto d=v.impactFrame(i).o-p;
                value+=v.sections[i].fire/(1+infantry::dot(d,d));
            }
        }
        return value;
    }
    bool emit(Vec p,Medium k,const AirProfiles& rules,float amount=1) {
        if(!rules.enabled || k==Medium::fire || amount<=0) return false;
        auto& a=rules.media[int(k)];
        if(clouds.size()>=limit) {
            // Preserve local extinction when sources coincide under pressure.
            for(auto& c:clouds) if(c.kind==k && c.density(p)>0) {
                c.extinction=std::min(64.f,c.extinction+a.opacity*amount);
                c.age=0;
                return true;
            }
            ++rejected;
            return false;
        }
        clouds.push_back({p,{a.radius,a.radius,a.radius},a.opacity*amount,0,k});
        return true;
    }
};
}
