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
    ContactReader reader;
    std::vector<Instance> active;
    EffectFrame frame;
public:
    const EffectFrame& update(ContactView log,const Terrain* terrain=nullptr,Vec wind={.94f,0,.21f}) {
        if(reader.changed(log)) active.clear();
        auto arrivals=reader.read(log);
        auto ordinal=log.entries.size()-arrivals.size();
        for(const Impact& hit:arrivals) {
            auto key=std::uint32_t(hit.born)*7919u+std::uint32_t(ordinal++)*104729u;
            auto response=responseFor(hit);
            bool blast=response==Response::blast;
            if(response==Response::body || log.tick-hit.born>=(blast ? 600 : 120)) continue;
            Vec v=hit.incident;
            if(blast) v.y=0;
            float speed=std::sqrt(length2(v.x,v.z)+v.y*v.y);
            Vec outward=speed>.001f ? v*(-1.f/speed) : Vec{0,0,1};
            auto& e=active.emplace_back(Instance{hit.point+outward*.38f,hit.born,hit.born,blast,{}});
            ParticleSource source(key);
            if(blast) source.blast(e.particles,hit.point,outward);
            else source.impact(e.particles,hit.point,outward,response==Response::metal);
        }
        frame.particles.clear();
        frame.lights.clear();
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
