// Mission burst data schedules live rounds. RangeState resolves impacts and
// damage. The menu consumes spatial audio cues from the same contact stream.
#pragma once
#include "sequence.hpp"
#include "../../range/simulation.hpp"
#include "../../range/projectiles.hpp"
#include "../../range/effects.hpp"
#include "../../range/sound.hpp"

namespace top::range::backdrop {
struct Burst {
    int tick,interval;
    Vec source;
    float speed,echo,volume;
    Emission tracer;
    unsigned profile{},vehicle{};
    Cue report=Cue::shot;
    int tracerEvery=1;
    std::vector<Vec> targets;
    Burst(const content::Catalog& c,const content::Record& r,float duration) {
        tick=r.integer("tick",0,int(duration*100));
        interval=r.integer("interval_ticks",1,1000);
        source={float(r.number("x",-100000,100000)),float(r.number("y",-10000,10000)),float(r.number("z",-100000,100000))};
        speed=float(r.number("speed_mps",10,3000));
        volume=float(r.number("volume",0,2));
        echo=float(r.number("echo_m",0,500));
        if(r.values.contains("vehicle")) vehicle=r.integer("vehicle",0,63);
        auto sound=r.get("report","rifle");
        content::check(sound=="rifle" || sound=="machine_gun",r.id+" invalid burst report");
        if(sound=="machine_gun") report=Cue::machineGun;
        if(r.values.contains("tracer_every")) tracerEvery=r.integer("tracer_every",1,32);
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
    struct Sound { float time; Cue cue; Vec at; float level,echo; float pitch=1; };
    std::vector<Sound> sounds;
    Effects effects;
    float lastAudio=-1;
    unsigned fired{};
    void launch(std::span<const Burst> bursts,RangeState& state) {
        int tick=int(state.contacts.tick);
        for(auto& b:bursts) {
            int delta=tick-b.tick;
            if(delta<0 || delta%b.interval || size_t(delta/b.interval)>=b.targets.size()) continue;
            int shot=delta/b.interval;
            auto aim=state.vehicles.at(b.vehicle).body.pose.point(b.targets[shot])-b.source;
            content::check(infantry::length(aim)>.01f,"Invalid shot origin");
            state.flight.launch(b.source,infantry::unit(aim)*b.speed,shot%b.tracerEvery?Ammo::ball:Ammo::tracer,RoundSource::incoming,b.profile);
            ++fired;
            float pitch=b.report==Cue::machineGun ? .97f+.01f*((shot*5+b.tick)%7) : 1.f;
            sounds.push_back({tick*.01f,b.report,b.source,b.volume,b.echo,pitch});
        }
    }
    void impacts(const Contacts& log,uint64_t first) {
        for(;first<log.total();++first) {
            auto& hit=log.entries.at(first-log.first);
            sounds.push_back({float(hit.born)*.01f,hit.surface==Surface::steel?Cue::ring:Cue::thud,hit.point,1,0});
        }
    }
    void play(Mixer& mixer,const Player& view,float t,bool motion) {
        if(!motion) {lastAudio=t;return;}
        if(t<lastAudio) lastAudio=-1;
        for(auto& s:sounds) if(lastAudio<s.time && s.time<=t && t-s.time<.25f) {
            mixer.start(s.cue,s.level,s.at,view,0,s.pitch);
            if(s.echo>0) mixer.start(s.cue,s.level*.24f,s.at,view,s.echo,.82f*s.pitch);
        }
        lastAudio=t;
    }
};
}
