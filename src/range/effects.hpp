// presentation.hpp and range.cpp use this file to advance independent client effects for each impact.
// It uses particles.hpp to emit and integrate short-lived visual particles.
#pragma once
#include "particles.hpp"

namespace top::range {
class Effects {
    struct Instance {
        Vec origin;
        std::int64_t born,advanced;
        bool blast;
        std::vector<Particle> particles;
    };
    struct Mark { Vec point; std::int64_t tick; };
    std::vector<Mark> marks;
    ContactReader reader;
    std::vector<Instance> active;
    EffectFrame frame;
    std::int64_t last{};
public:
    EffectFrame& update(ContactView log,const Terrain* terrain=nullptr,Vec wind={.94f,0,.21f}) {
        const auto& set=assets().emitters;
        const auto& sparks=set.sparks;
        if(reader.changed(log)) { active.clear(); frame.bursts.clear(); marks.clear(); frame.overflow=0; }
        frame.particles.clear();
        frame.lights.clear();
        frame.clock=float(log.tick&65535);
        // Preserve full tick age across log jumps. Compact only expired entries.
        if(log.tick<last || log.tick-last>=65536) frame.bursts.clear();
        last=log.tick;
        std::erase_if(frame.bursts,[&](auto& b){
            return ((int(frame.clock)-int(b.style.y))&65535)>=sparks.duration+sparks.delay;
        });
        std::erase_if(marks,[&](auto& m){return log.tick-m.tick>=90;});
        auto arrivals=reader.read(log);
        auto ordinal=log.endSequence()-arrivals.size();
        for(const Impact& hit:arrivals) {
            auto key=std::uint32_t(hit.born)*7919u+std::uint32_t(ordinal++)*104729u;
            auto response=responseFor(hit);
            bool blast=response==Response::blast;
            auto elapsed=log.tick-hit.born;
            if(response==Response::body || (response!=Response::metal && elapsed>=(blast ? 600 : 120))) continue;
            Vec v=hit.incident;
            if(blast) v.y=0;
            float speed=std::sqrt(length2(v.x,v.z)+v.y*v.y);
            Vec outward=speed>.001f ? v*(-1.f/speed) : Vec{0,0,1};
            if(response==Response::metal) {
                auto age=log.tick-hit.born;
                Vec n=infantry::length(hit.normal)>.01f?infantry::unit(hit.normal):outward;
                if(age<90 && marks.size()<std::size_t(set.burstLimit)) marks.push_back({hit.point+n*.012f,hit.born});
                if(!sparks.enabled || !set.sparkCount || age>=sparks.duration+sparks.delay) continue;
                if(frame.bursts.size()>=std::size_t(set.burstLimit)) { ++frame.overflow; continue; }
                Vec reflected=n*(2*infantry::dot(n,outward))-outward;
                float floor=terrain?terrain->ground(hit.point.x,hit.point.z):0;
                frame.bursts.push_back({hit.point+n*.012f,n,reflected,
                    {floor,wind.x,wind.z},{-1.f-float(key&0xffffff),float(hit.born&65535),speed>0?saturate(speed/420.f):1.f}});
                continue;
            }
            auto& e=active.emplace_back(Instance{hit.point+outward*.38f,hit.born,hit.born,blast,{}});
            ParticleSource source(key);
            if(blast) source.blast(e.particles,hit.point,outward);
            else source.impact(e.particles,hit.point,outward);
        }
        for(auto& m:marks)
            frame.particles.push_back({m.point,{},{},{.032f,.032f,saturate((90-(log.tick-m.tick))/56.f)},{7,0,0}});
        for(auto& b:frame.bursts) {
            int age=((int(frame.clock)-int(b.style.y))&65535)-sparks.delay;
            if(age>=0 && age<4) frame.illuminate(b.point,sparks,(1-age*.25f)*b.style.z);
        }
        // Scheduled sources are shared state. Sample by age so late joins,
        // repeated frames and a second camera never emit duplicate trails.
        for(auto& launch:set.launches) {
            if(launch.tick>log.tick) break;
            const auto& e=launch.spec;
            float t=float(log.tick-launch.tick-e.delay)*.01f;
            float fade=launch.brightness(t);
            if(!fade) continue;
            Vec air=assets().wind;
            Vec at=launch.location(t,air);
            if(terrain && at.y<terrain->ground(at.x,at.z)) continue;
            Vec previous=at;
            // Join successive wind-advected samples. Fast flares must not
            // separate into dots as the distance between samples increases.
            for(int i=1;i<=e.trails;++i) {
                float dt=std::min(t,i*e.interval);
                if(dt<=0) break;
                float u=dt/(e.interval*(e.trails+1));
                Vec start=launch.location(t-dt,air);
                Vec p=start+air*dt+Vec{0,.4f*dt,0};
                float size=e.smoke*(1+3*u);
                frame.particles.push_back({previous,e.rgb,previous-p,{size,1,.34f*(1-u)*fade},
                                           {float(ParticleKind::trail),0,0}});
                previous=p;
                if(dt==t) break;
            }
            frame.luminous(at,at-launch.location(std::max(0.f,t-e.shutter),air),e,fade);
        }
        frame.soft=false;
        frame.flow=(wind+Vec{0,.72f,0})*(float(log.tick)*.01f);
        for(auto& e:active) {
            auto ticks=log.tick-e.born;
            if(ticks>=(e.blast ? 600 : 120)) {
                e.particles.clear();
                continue;
            }
            // A delayed consumer catches up in identical 10 ms steps. A
            // repeat draw or a second camera at this tick advances nothing.
            auto elapsed=log.tick-e.advanced;
            if(elapsed>0) {
                std::size_t live=0;
                for(auto& p:e.particles) {
                    if(!p.advance(elapsed,wind,terrain)) continue;
                    e.particles[live++]=p;
                }
                e.particles.resize(live);
                e.advanced=log.tick;
            }
            if(e.blast && ticks<25) frame.lights.push_back({e.origin,std::exp(-.28f*float(ticks))});
            frame.soft|=e.blast;
            for(const auto& p:e.particles) frame.particles.push_back(p.sprite(e.blast));
        }
        std::erase_if(active,[](const Instance& e){return e.particles.empty();});
        return frame;
    }
};
} // namespace top::range
