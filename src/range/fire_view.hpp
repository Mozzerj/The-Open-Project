// Presentation prepares the same flame volumes, embers and local lights for
// both eyes. Flame appearance cannot change fuel use or smoke obstruction.
#pragma once
#include "frame.hpp"
#include "contact_view.hpp"
namespace top::range {
inline void drawAir(EffectFrame& fx,ContactView log,Vec eye,Vec wind,const Truck* truck,std::span<const Truck> extra) {
    const auto& r=assets().emitters.air;
    fx.hot={};
    if(!r.enabled) return;
    float best=0;
    auto flame=[&](Vec p,float heat){
        float strength=saturate(heat);
        if(strength<.01f) return;
        float t=float(log.tick%360000)*.01f;
        float phase=p.x*7+p.z*11;
        float size=r.size*std::sqrt(strength);
        float power=strength*r.power*(.87f+.1f*std::sin(12*t+phase)+.03f*std::sin(27*t));
        Vec light=p+Vec{0,.5f*size,0};
        float weight=power/(1+infantry::dot(light-eye,light-eye));
        if(weight>best) {
            best=weight;
            fx.hot={light.x,light.y+size*.6f,light.z,size*r.haze};
        }
        fx.soft=true;
        bool grouped=false;
        for(auto& l:fx.lights) if(l.colour==r.flame && infantry::length(l.point-light)<2) {
            l.intensity=std::max(l.intensity,power);
            grouped=true;
            break;
        }
        if(!grouped) fx.lights.push_back({light,power,r.flame,.025f});
        for(int i=0;i<3;++i) {
            float a=phase+i*2.0944f;
            float h=size*(.4f+.16f*std::sin(9*t+a));
            Vec at=p+Vec{.16f*size*std::cos(a),h,.16f*size*std::sin(a)}+wind*(h*.08f);
            fx.particles.push_back({at,r.flame*power,{},{.23f*size,h,.23f*size},{14,6,-1}});
        }
        for(int i=0;i<r.embers;++i) {
            float a=phase+i*2.4f;
            float age=t*.8f+a;
            age-=std::floor(age);
            Vec rise=Vec{.4f*std::cos(a),1.9f,.4f*std::sin(a)}*size+wind*.18f;
            fx.particles.push_back({p+rise*age,r.flame,rise*.016f,{.006f,2,power*(1-age)},{11,0,0}});
        }
    };
    if(log.air) {
        for(auto& c:log.air->clouds) {
            auto& m=r.media[int(c.kind)];
            fx.particles.push_back({c.p,m.tint,{},c.radius,{14,c.extinction*r.visible,m.noise}});
            fx.soft=true;
        }
        for(auto& b:log.air->fires) if(b.fuel>0) flame(b.p,b.heat);
        for(auto& p:log.air->scars) if(length2(p.x-eye.x,p.z-eye.z)<10000)
            fx.particles.push_back({p,{.055f,.045f,.035f},{0,1,0},{r.size,r.size,.8f},{13,0,0}});
    }
    auto section=[&](const Truck& v) {
        for(int i=0;i<int(v.sections.size());++i)
            if(float amount=v.sections[i].fire) flame(v.impactFrame(i).o,amount);
    };
    if(truck) section(*truck);
    for(auto& other:extra) section(other);
}
}
