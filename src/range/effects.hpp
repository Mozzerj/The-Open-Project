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
    struct Mark {
        Vec point,normal,tint;
        ContactFace face;
        std::int64_t tick;
        float size;
        unsigned cell;
    };
    // A bounded set of 8 m buckets. Evict the oldest mark locally before
    // touching other areas. Hash collisions only shorten cosmetic retention.
    std::array<unsigned,1024> occupancy{};
    void stamp(const Impact& hit,Vec n,const Reaction& a,const Reactions& rules) {
        unsigned cell=(unsigned(int(std::floor(hit.point.x/8)))*7919u ^
                       unsigned(int(std::floor(hit.point.z/8)))*104729u)%occupancy.size();
        Mark m{hit.point,n,a.tint,hit.face,hit.born,a.mark,cell};
        bool full=occupancy[cell]>=unsigned(rules.cellLimit);
        if(full || marks.size()>=unsigned(rules.capacity)) {
            Mark* oldest=nullptr;
            for(auto& old:marks) if((!full || old.cell==cell) && (!oldest || old.tick<oldest->tick)) oldest=&old;
            --occupancy[oldest->cell];
            *oldest=m;
        } else marks.push_back(m);
        ++occupancy[cell];
    }
    std::vector<Mark> marks;
    ContactReader reader;
    std::vector<Instance> active;
    EffectFrame frame;
    std::int64_t last{};
public:
    EffectFrame& update(ContactView log,const Terrain* terrain=nullptr,Vec wind={.94f,0,.21f},
                        ObjectView objects={},const Truck* primary=nullptr,std::span<const Truck> others={}) {
        const auto& set=assets().emitters;
        const auto& sparks=set.sparks;
        const auto& rules=set.impacts;
        frame.wind=wind;
        if(reader.changed(log) || log.tick<last) { active.clear(); frame.bursts.clear(); frame.debris.clear(); marks.clear(); occupancy={}; frame.overflow=0; }
        frame.particles.clear();
        frame.lights.clear();
        frame.brightestFlare={};
        frame.clock=float(log.tick&65535);
        // Preserve full tick age across log jumps. Compact only expired entries.
        if(log.tick<last || log.tick-last>=65536) { frame.bursts.clear(); frame.debris.clear(); }
        last=log.tick;
        std::erase_if(frame.bursts,[&](auto& b){
            return ((int(frame.clock)-int(b.style.y))&65535)>=sparks.duration+sparks.delay;
        });
        std::erase_if(frame.debris,[&](auto& b){return ((int(frame.clock)-int(b.style.y))&65535)>=120;});
        std::erase_if(marks,[&](auto& m){
            if(log.tick-m.tick<rules.lifetime) return false;
            --occupancy[m.cell];
            return true;
        });
        auto arrivals=reader.read(log);
        auto ordinal=log.endSequence()-arrivals.size();
        for(const Impact& hit:arrivals) {
            auto key=std::uint32_t(hit.born)*7919u+std::uint32_t(ordinal++)*104729u;
            auto response=responseFor(hit);
            bool blast=response==Response::blast;
            auto elapsed=log.tick-hit.born;
            if((response==Response::body && !hit.face.host) || elapsed<0 || elapsed>=(blast?600:std::max({120,rules.lifetime,sparks.duration+sparks.delay}))) continue;
            Vec v=hit.incident;
            if(blast) v.y=0;
            float speed=std::sqrt(length2(v.x,v.z)+v.y*v.y);
            Vec outward=speed>.001f ? v*(-1.f/speed) : Vec{0,0,1};
            if(!blast) {
                const auto& a=reactionFor(hit,rules);
                Vec n=infantry::length(hit.normal)>.01f?infantry::unit(hit.normal):outward;
                if(a.mark>0 && elapsed<rules.lifetime) stamp(hit,n,a,rules);
                bool spray=elapsed<120 && ((rules.clouds && a.cloud>0) || (rules.chips && a.chip>0));
                bool hot=a.sparks && sparks.enabled && set.sparkCount && elapsed<sparks.duration+sparks.delay;
                if(!spray && !hot) continue;
                float floor=terrain?terrain->ground(hit.point.x,hit.point.z):0;
                // Ground impacts can use the actual deformed contact directly.
                if(!hit.face.host && n.y>.45f && std::abs(floor-hit.point.y)<.5f) floor=hit.point.y;
                float birth=float(hit.born&65535);
                float energy=speed>0?saturate(speed/420.f):1.f;
                if(spray) {
                    if(frame.debris.size()>=unsigned(set.burstLimit)) ++frame.overflow;
                    else {
                        // Quantised shape (8), restitution (8), launch speed (8)
                        // fit exactly in the existing float instance attribute.
                        unsigned shape=unsigned(std::round(a.stretch*25)) |
                            (unsigned(std::round(a.bounce*255))<<8) |
                            (unsigned(std::round(a.speed*(.45f+.55f*energy)*12))<<16);
                        frame.debris.push_back({hit.point+n*.012f,n,a.tint,
                            {a.cloud*assets().sizeScale,a.chip*assets().sizeScale,float(shape)},
                            {16.f+float(key&0x7fffff),birth,std::min(floor,hit.point.y)}});
                    }
                }
                if(!hot) continue;
                if(frame.bursts.size()>=std::size_t(set.burstLimit)) { ++frame.overflow; continue; }
                Vec reflected=n*(2*infantry::dot(n,outward))-outward;
                frame.bursts.push_back({hit.point+n*.012f,n,reflected,
                    {floor,wind.x,wind.z},{-1.f-float(key&0xffffff),birth,energy}});
                continue;
            }
            auto& e=active.emplace_back(Instance{hit.point+outward*.38f,hit.born,hit.born,true,{}});
            ParticleSource(key).blast(e.particles,hit.point,outward);
        }
        for(auto& m:marks) {
            Vec p=m.point,n=m.normal;
            auto& face=m.face;
            if(face.host) {
                infantry::Frame f;
                if(face.host<0) {
                    auto i=unsigned(-(face.host+1));
                    if(i>=objects.size()) continue;
                    f=objects[i].frame();
                } else {
                    auto v=primary;
                    if(!v || v->host!=face.host) {
                        v=nullptr;
                        for(auto& t:others) if(t.host==face.host) { v=&t; break; }
                    }
                    if(!v || unsigned(face.part)>=v->spec().damage.zones.size()) continue;
                    f=v->impactFrame(face.part);
                }
                p=f.point(face.local);
                n=f.x*face.axis.x+f.y*face.axis.y+f.z*face.axis.z;
            }
            float fade=assets().opacityScale*saturate(float(rules.lifetime-(log.tick-m.tick))/std::min(100,rules.lifetime));
            frame.particles.push_back({p+n*.003f,m.tint,n,{m.size*assets().sizeScale,m.size*assets().sizeScale,fade},{13,0,0}});
        }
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
            if(e.light*fade>frame.brightestFlare.intensity) frame.brightestFlare=frame.lights.back();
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
