// The preview loader samples vehicle collision once per authored round.
// Playback then reads immutable streaks, sound cues and normal impact events.
#pragma once
#include "sequence.hpp"
#include "scenic_track.hpp"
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
        Vec from,to;
        float start,end;
        const Emission* emitter;
    };
    struct Sound { float time; Cue cue; Vec at; float level,echo; };
    std::vector<Round> rounds;
    std::vector<Impact> contacts;
    std::vector<Sound> sounds;
    Effects effects;
    std::uint64_t stream=1;
    int previous=-1;
    float lastAudio=-1;
    void prepare(std::span<const Burst> bursts,Truck& prop,auto place) {
        for(auto& b:bursts) {
            int tick=b.tick;
            for(auto aim:b.targets) {
                place(tick*.01f);
                auto delta=prop.body.pose.point(aim)-b.source;
                float distance=infantry::length(delta);
                content::check(distance>.01f,"Scene shot starts at its target");
                auto dir=delta*(1/distance);
                Vec normal;
                int part=0;
                float hit=prop.trace(b.source,dir,distance+20,0,part,&normal);
                float end=tick*.01f,start=end-distance/b.speed;
                content::check(start>=0,"Scene shot starts before loop");
                float length=hit<0 ? distance+20 : hit;
                Vec target=b.source+dir*length;
                if(hit>=0) {
                    start=end-hit/b.speed;
                    content::check(start>=0,"Impact before loop");
                    ContactFace face;
                    bool metal=vehicleContact(face,prop,part,target,normal);
                    contacts.push_back({target,metal?Surface::steel:Surface::ordinary,0,tick,dir*b.speed,normal,face});
                    sounds.push_back({end,metal?Cue::ring:Cue::thud,target,b.volume,0});
                }
                rounds.push_back({b.source,target,start,start+length/b.speed,&b.tracer});
                sounds.push_back({start,Cue::shot,b.source,b.volume,b.echo});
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
        auto& fx=effects.update({std::span<const Impact>(contacts.begin(),end),tick,stream},nullptr,assets().wind,{},&prop);
        for(auto& r:rounds) {
            auto& e=*r.emitter;
            if(!e.enabled || t<r.start || t>r.end+e.shutter) continue;
            float dt=r.end-r.start;
            float head=saturate((t-r.start)/dt),tail=saturate((t-r.start-e.shutter)/dt);
            fx.luminous(infantry::blend(r.from,r.to,head),(r.to-r.from)*(head-tail),e,1);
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
