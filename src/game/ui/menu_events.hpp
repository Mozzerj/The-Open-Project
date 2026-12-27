// The preview loader records projectile flight against the prepared world.
// Playback then reads immutable streaks, sound cues and normal impact events.
#pragma once
#include "sequence.hpp"
#include "../../range/projectiles.hpp"
#include "../../range/effects.hpp"
#include "../../range/sound.hpp"

namespace top::range::backdrop {
struct Burst {
    int tick,interval;
    Vec source;
    float speed,echo,volume;
    Emission tracer;
    std::vector<Vec> targets;
    Burst(const content::Catalog& c,const content::Record& r,float duration) {
        tick=r.integer("tick",0,int(duration*100));
        interval=r.integer("interval_ticks",1,1000);
        source={float(r.number("x",-500,500)),float(r.number("y",-50,200)),float(r.number("z",-500,500))};
        speed=float(r.number("speed_mps",10,3000));
        volume=float(r.number("volume",0,2));
        echo=float(r.number("echo_m",0,500));
        tracer=data::emission(c.link(r,"emitter","emitter"),"streak");
        std::istringstream input(r.require("aim"));
        while((input>>std::ws).peek()!=EOF) {
            Vec p;
            content::check(bool(input>>p.x>>p.y>>p.z) && infantry::length(p)<=50 &&
                           targets.size()<32 && tick+interval*int(targets.size())<duration*100,r.id+" invalid burst aim or timing");
            targets.push_back(p);
        }
        content::check(!targets.empty(),r.id+" empty burst");
    }
};

struct Events {
    struct Round {
        float start{},end{};
        const Emission* emitter{};
        std::vector<Vec> path;
        Vec at(float time) const {
            if(time<=start) return path.front();
            if(time>=end) return path.back();
            float tick=(time-start)*100;
            size_t i=std::min(size_t(tick),path.size()-2);
            float dt=std::min(.01f,end-start-i*.01f);
            return infantry::blend(path[i],path[i+1],saturate((tick-i)*.01f/dt));
        }
    };
    struct Sound { float time; Cue cue; Vec at; float level,echo; };
    std::vector<Round> rounds;
    std::vector<Impact> contacts;
    std::vector<Sound> sounds;
    Effects effects;
    Vec flow{};
    std::uint64_t stream=1;
    int previous=-1;
    float lastAudio=-1;
    void prepare(std::span<const Burst> bursts,Truck& prop,const top::range::Scene& stage,auto place) {
        Queries queries{stage.world,stage.collision,{},{},&prop};
        Projectiles shots;
        for(auto& b:bursts) {
            int tick=b.tick;
            for(auto aim:b.targets) {
                place(tick*.01f);
                auto delta=prop.body.pose.point(aim)-b.source;
                float distance=infantry::length(delta);
                content::check(distance>.01f,"Scene shot starts at its target");
                auto dir=delta*(1/distance);
                auto& r=rounds.emplace_back();
                r.emitter=&b.tracer;
                r.start=tick*.01f-distance/b.speed;
                content::check(r.start>=0,"Scene shot starts before loop");
                sounds.push_back({r.start,Cue::shot,b.source,b.volume,b.echo});
                // Replay the actual 100 Hz flight. The moving armour and
                // road participate in the same nearest-contact query as play.
                auto index=shots.next;
                shots.launch(b.source,dir*b.speed,Ammo::tracer,RoundSource::incoming);
                auto& shot=shots.rounds[index];
                r.path.push_back(b.source);
                while(shot.ticks) {
                    float time=r.start+(r.path.size()-1)*.01f;
                    place(time+.01f);
                    bool impact=false;
                    shots.tick(queries,[&](Hit hit,Vec target,Vec velocity,Vec) {
                        impact=true;
                        r.end=time+std::min(.01f,hit.distance/infantry::length(velocity));
                        r.path.push_back(target);
                        ContactFace face{};
                        bool metal=hit.vehiclePart>=0 && vehicleContact(face,prop,hit.vehiclePart,target,hit.normal);
                        contacts.push_back({target,metal?Surface::steel:hit.surface,0,int(std::round(r.end*100)),velocity,hit.normal,face});
                        sounds.push_back({r.end,metal?Cue::ring:Cue::thud,target,b.volume,0});
                    },[](Vec,Vec,Vec,float){return false;});
                    if(impact) break;
                    r.path.push_back(shot.position);
                    r.end=time+.01f;
                }
                tick+=b.interval;
            }
        }
        std::stable_sort(contacts.begin(),contacts.end(),[](auto& a,auto& b){return a.born<b.born;});
    }
    EffectFrame& sample(float t,Truck& prop) {
        int tick=int(t*100+.0001f);
        if(tick<previous) ++stream;
        previous=tick;
        auto end=std::upper_bound(contacts.begin(),contacts.end(),tick,[](int a,const Impact& b){return a<b.born;});
        auto& fx=effects.update({std::span<const Impact>(contacts.begin(),end),tick,stream},nullptr,flow,{},&prop);
        for(auto& r:rounds) {
            auto& e=*r.emitter;
            if(!e.enabled || t<r.start || t>r.end+e.shutter) continue;
            Vec head=r.at(t);
            fx.luminous(head,head-r.at(t-e.shutter),e,1);
        }
        return fx;
    }
    void play(Mixer& mixer,const Player& view,float t,bool motion) {
        if(!motion) {lastAudio=t;return;}
        if(t<lastAudio) lastAudio=-1;
        for(auto& s:sounds) if(lastAudio<s.time && s.time<=t && t-s.time<.25f) {
            mixer.start(s.cue,s.level,s.at,view);
            if(s.echo>0) mixer.start(s.cue,s.level*.24f,s.at,view,s.echo,.82f);
        }
        lastAudio=t;
    }
};
}
