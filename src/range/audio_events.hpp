// client.hpp and range.cpp use this file to turn contact and movement changes into positional cues.
// It uses range_cues.hpp to classify contact events for the visual and audio consumers.
#pragma once
#include "range_cues.hpp"
#include "sound.hpp"
#include "physical_objects.hpp"
#include "ridge_motion.hpp"

namespace top::range {
// At most eight ticks elapse per pump, well below a 50-tick stride.
template<class Play>
void footfalls(int before,int now,Play play) {
    using namespace infantry;
    if(before<0 || now<0 || before/strideTicks==now/strideTicks ||
       (now-before+cycleTicks)%cycleTicks>8) return;
    auto at=footprint(now/strideTicks).o;
    play(Cue::step,.46f,at);
}

// Only live transitions generate cues. Replaying simulation input is silent.
template<class Play>
void soundEvents(const WeaponSounds& before,const WeaponSounds& now,const Player& p,Play play) {
    Vec ear=p.camera(),right=p.viewRight(),up=p.viewUp();
    Vec receiver=ear+p.look()*.24f+right*(.15f*p.shoulderSide())-up*.22f;
    if (now.shots>before.shots)
        play(Cue::shot,.74f,ear+p.look()*now.muzzle+right*(p.shoulderSide()*.16f*(1-p.aim))-up*(.17f-.10f*p.aim));
    if (now.emptyClicks>before.emptyClicks) play(Cue::click,.4f,receiver);
    if (now.removals>before.removals) play(Cue::release,.45f,receiver);
    if (now.insertions>before.insertions) play(Cue::insert,.5f,receiver);
}

template<class Play>
void impactSounds(std::span<const Impact> events,Play play) {
    for(const auto& e:events) {
        auto response=responseFor(e);
        Cue cue=response==Response::blast ? Cue::blast : response==Response::metal ? Cue::ring : Cue::thud;
        play(cue,cue==Cue::blast ? 1.f : .78f,e.point);
    }
}

// Approximate early reflections off nearby scenery. Use the return point
// as a secondary source and include the outward path in the onset delay.
inline void fireReflections(Mixer& mixer,const Player& p,const Sight& geometry) {
    Vec origin=p.camera(),axis=p.lateral();
    for (Vec dir:{axis,axis*(-1),Vec{0,1,0},Vec{-axis.z,0,axis.x}}) {
        float t=geometry.trace(origin,dir,32,.15f);
        if (t>0) mixer.start(Cue::shot,.19f/(1+.05f*t),origin+dir*t,p,t);
    }
}
// Advance the cursor even on muted frames. Resuming cannot replay old contacts.
class RangeAudio {
    ContactReader reader;
    WeaponSounds previous;
    int patrol{};
public:
    void update(Mixer& mixer,bool enabled,const Sight& geometry,const Player& listener,
                const WeaponSounds& weapon,int patrolPhase,ContactView log,ObjectView objects={}) {
        const bool resetAudio=reader.changed(log);
        auto arrivals=reader.read(log);
        if(resetAudio) {
            mixer.clear();
            previous={};
            patrol={};
        }
        if(enabled) {
            auto play=[&](Cue cue,float gain,Vec source) {
                Vec path=source-listener.camera();
                float distance=infantry::length(path);
                if(distance>.02f && blockedByObject(objects,listener.camera(),path*(1/distance),distance-.02f))
                    gain*=.36f;
                mixer.start(cue,gain,source,listener);
                if(cue==Cue::shot) fireReflections(mixer,listener,geometry);
            };
            footfalls(patrol,patrolPhase,play);
            soundEvents(previous,weapon,listener,play);
            impactSounds(arrivals,play);
        }
        previous=weapon;
        patrol=patrolPhase;
    }
};
} // namespace top::range
