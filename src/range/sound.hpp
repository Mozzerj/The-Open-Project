#pragma once
#include "rifle.hpp"

namespace top::range {
enum class Cue { shot, release, insert, click, thud, ring, count };
constexpr int sampleRate=48000;
using Clip=std::vector<std::int16_t>;

// Build short mono samples once. The deterministic noise source is private
// to synthesis so playback cannot advance simulation or scene state.
inline Clip synthesize(Cue cue) {
    Clip samples(cue==Cue::shot || cue==Cue::ring ? 33600 : 12000);
    std::uint32_t seed=731u;
    float low=0,mid=0,previous=0;
    for (std::size_t i=0;i<samples.size();++i) {
        float t=float(i)/sampleRate;
        seed=seed*1664525u+1013904223u;
        float n=float(seed>>8)/8388608.f-1;
        low+=.036f*(n-low);
        mid+=.28f*(n-mid);
        float high=n-previous;
        previous=n;
        auto tone=[&](float hz) { return std::sin(6.2831853f*hz*t); };
        auto decay=[&](float rate) { return std::exp(-rate*t); };
        float v=0;
        switch(cue) {
        case Cue::shot:
            v=(1.05f*n+.32f*high)*decay(135)+(.46f*tone(89)+2.5f*mid)*decay(35)
                +(1.75f*low+.19f*mid)*decay(8);
            for (int delay:{2040,3984,7248})
                if (i>=std::size_t(delay)) v+=.16f*samples[i-delay]/16384.f;
            break;
        case Cue::ring:
            v=.8f*n*decay(110)+(.36f*tone(917)+.21f*tone(1543)+.12f*tone(2417))*decay(8);
            break;
        case Cue::thud:
            v=(2*mid+.4f*tone(155))*decay(46)+.32f*n*decay(27);
            break;
        case Cue::release:
        case Cue::insert:
        case Cue::click: {
            bool seat=cue==Cue::insert;
            v=(.65f*high+.33f*tone(seat ? 710.f : 1520.f))*decay(180);
            if (cue!=Cue::click) {
                float lag=t-(seat ? .036f : .071f);
                if (lag>0) v+=(1.5f*mid+.37f*tone(seat ? 260.f : 510.f))*std::exp(-lag*53);
                v+=.22f*mid*decay(14);
            }
            break;
        }
        default: break;
        }
        float fade=std::min(1.f,float(samples.size()-i)/480);
        samples[i]=std::int16_t(16384.f*fade*std::tanh(v));
    }
    return samples;
}

// Consume the live frame's state transitions only. Verification is silent.
template<class Play>
void soundEvents(const Rifle& before,const Rifle& now,Vec ear,Play play) {
    if (now.shots>before.shots) play(Cue::shot,.56f);
    if (now.emptyClicks>before.emptyClicks) play(Cue::click,.32f);
    if (!before.loading && now.loading) play(Cue::release,.36f);
    if (before.loading && !now.loading && now.reserve<before.reserve) play(Cue::insert,.4f);
    if (now.impacts>before.impacts) {
        Vec d=now.impact-ear;
        float distance=std::sqrt(length2(d.x,d.z)+d.y*d.y);
        play(now.panel ? Cue::ring : Cue::thud,.55f/(1+distance*.035f));
    }
}
} // namespace top::range
