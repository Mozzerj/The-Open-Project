// Simulation, scopes and the two renderers use the same session field, clock
// and optical units. Weather supplies the front at the observer. No render
// resource is needed by the authority or read back from a client.
#pragma once
#include "session_assets.hpp"
#include "weather.hpp"

namespace top::range {
struct Atmosphere {
    const VolumeProfile* profile{};
    Vec air{},offset{}; // extinction per metre, upper fraction, inverse scale height / normalised UV
    bool enabled() const {return profile && profile->enabled;}
    static float heightMean(float a,float b,float inverseHeight) {
        float d=std::abs(a-b)*inverseHeight;
        return std::exp(std::min(8.f,-std::min(a,b)*inverseHeight))*
               (d<.001f?1-.5f*d:(1-std::exp(-d))/d);
    }
    // Exponential on either side of the mist plane, continuous on crossings.
    static float mistMean(float a,float b) {
        float d=std::abs(b-a);
        if(d<.001f) return std::exp(-std::abs(.5f*(a+b)));
        if(a*b>=0) return heightMean(std::abs(a),std::abs(b),1);
        return (2-std::exp(-std::abs(a))-std::exp(-std::abs(b)))/d;
    }
    // Trilinear with texel centres at (i+.5)/size, matching the GPU sampler.
    float cloudDensity(Vec point) const {
        const auto& v=*profile;
        if(!v.field) return 0;
        float h=(point.y-v.base)/v.height;
        if(h<=0 || h>=1) return 0;
        constexpr int n=VolumeProfile::side,k=VolumeProfile::levels;
        auto at=[](float u) {return (u-std::floor(u))*n-.5f;};
        float x=at(point.x/v.period-offset.x),z=at(point.z/v.period-offset.z);
        float y=h*(k-1);
        int i=int(std::floor(x)),j=int(std::floor(z)),l=int(y);
        // Interpolating bounded bytes needs no general-purpose lerp checks.
        auto mix=[](float a,float b,float f){return a+(b-a)*f;};
        auto plane=[&](int layer) {
            auto sample=[&](int a,int b) {
                return float((*v.field)[4*((layer*n+(b&(n-1)))*n+(a&(n-1)))]);
            };
            return mix(mix(sample(i,j),sample(i+1,j),x-i),
                             mix(sample(i,j+1),sample(i+1,j+1),x-i),z-j);
        };
        return mix(plane(l),plane(std::min(k-1,l+1)),y-l)/255.f;
    }
    float cloudDepth(Vec a,Vec dir,float length) const {
        const auto& v=*profile;
        float lo=0,hi=std::min(length,v.range);
        if(!v.field || hi<=0) return 0;
        if(std::abs(dir.y)<1.e-7f) {
            if(a.y<=v.base || a.y>=v.base+v.height) return 0;
        } else {
            float s=(v.base-a.y)/dir.y,t=(v.base+v.height-a.y)/dir.y;
            lo=std::max(lo,std::min(s,t)); hi=std::min(hi,std::max(s,t));
            if(hi<=lo) return 0;
        }
        int count=std::clamp(int(std::ceil((hi-lo)*32/v.height)),1,v.steps);
        float step=(hi-lo)/count,sum=0;
        for(int i=0;i<count;++i) sum+=cloudDensity(a+dir*(lo+(i+.5f)*step));
        return sum*step*v.extinction;
    }
    float transmission(Vec a,Vec b,float response=1) const {
        if(!enabled() || response<=0) return 1;
        Vec d=b-a;
        float length=infantry::length(d);
        if(length<.0001f) return 1;
        const auto& v=*profile;
        float depth=air.x*std::lerp(heightMean(a.y,b.y,air.z),1.f,air.y);
        if(v.mistExtinction>0) depth+=v.mistExtinction*mistMean(
            (a.y-v.mistLevel)/v.mistHeight,(b.y-v.mistLevel)/v.mistHeight);
        return std::exp(-response*(length*depth+cloudDepth(a,d*(1/length),length)));
    }
};
inline float airExtinction(float front) {
    const auto& s=assets();
    float clear=3.912f/s.visibilityMetres;
    return front>0 && s.stormVisibility>0 ? std::lerp(clear,3.912f/s.stormVisibility,front) : clear;
}
inline Atmosphere atmosphere(float front,std::int64_t ticks) {
    const auto& s=assets();
    auto& v=s.volume;
    if(!v.enabled) return {};
    // The base wind moves the whole periodic field coherently. Local gusts
    // affect individual aerosol parcels. Use doubles before wrapping long saves.
    double t=double(ticks)*.01*v.drift/v.period;
    auto phase=[&](float wind){return float(std::fmod(wind*t,1.));};
    return {&v,{airExtinction(front),s.upperHaze,1/s.fogHeight},{phase(s.wind.x),0,phase(s.wind.z)}};
}
inline Atmosphere atmosphere(const Weather* weather,std::int64_t ticks,Vec eye) {
    if(!assets().volume.enabled) return {};
    float front=weather && weather->layout && assets().stormVisibility>0 ?
        weather->layout->observer(eye,ticks).cloud : 0;
    return atmosphere(front,ticks);
}
}
