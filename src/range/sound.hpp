#pragma once
#include "rifle.hpp"

namespace top::range {
enum class Cue { shot, release, insert, click, thud, ring, step, blast, count };
constexpr int sampleRate=48000;
using Clip=std::vector<std::int16_t>;

// Build short mono samples once. The deterministic noise source is private
// to synthesis so playback cannot advance simulation or scene state.
inline Clip synthesize(Cue cue) {
    Clip samples(cue==Cue::blast ? sampleRate*2 : cue==Cue::shot || cue==Cue::ring ? 33600 : 12000);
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
        case Cue::blast: {
            // Broadband onset, descending low end and scattered reflections.
            float thump=std::sin(6.2831853f*(42*t+3.3f*(1-std::exp(-21*t))));
            v=1.9f*n*decay(97)+1.55f*mid*decay(17)+.82f*thump*decay(9)
                +3.6f*low*decay(3.8f);
            for(int lag:{4283,7211,13091,21073})
                if(int(i)>lag) v+=.19f*samples[i-lag]/16384.f;
            break;
        }
        case Cue::step: {
            float scuff=std::max(0.f,t-.043f);
            v=(1.7f*low+.57f*tone(84))*decay(39);
            if(scuff>0) v+=(.83f*mid+.09f*n)*std::exp(-scuff*29);
            break;
        }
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

// A world source keeps its position while the listener moves. Local cues
// start at the weapon. All positions use the same metre scale as the renderer.
struct Ears {
    float gain[2]{}, filter[2]{};
    int lag[2]{};
};

inline float dotAudio(Vec a,Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float distanceTo(Vec d) { return std::sqrt(dotAudio(d,d)); }
inline Ears spatialise(const Player& listener,Vec source,float level) {
    Vec d=source-listener.camera();
    float distance=distanceTo(d);
    Vec unit=d*(1/std::max(distance,.001f));
    float pan=std::clamp(dotAudio(unit,listener.viewRight()),-1.f,1.f);
    float behind=std::max(0.f,-dotAudio(unit,listener.look()));
    float below=std::max(0.f,-dotAudio(unit,listener.viewUp()));
    float gain=level*(1-.22f*behind)/(1+.035f*distance);
    Ears result;
    for (int ch=0;ch<2;++ch) {
        float side=ch ? pan : -pan;
        float shadow=std::max(0.f,-side);
        result.gain[ch]=gain*std::sqrt(.5f+.445f*side);
        result.lag[ch]=int(std::round(shadow*.00063f*sampleRate));
        result.filter[ch]=1/(1+3.8f*shadow+2.4f*behind+.7f*below+.012f*distance);
    }
    return result;
}

class Mixer {
    struct Voice {
        bool active{};
        Cue cue{};
        Vec source{};
        float level{};
        int cursor{};
        Ears ears{};
        float filtered[2]{};
    };
    std::array<Voice,32> voices{};
    std::array<Clip,static_cast<std::size_t>(Cue::count)> clips;
public:
    static constexpr int frames=sampleRate/100;
    using Block=std::array<std::int16_t,2*frames>;
    Mixer() {
        for (std::size_t i=0;i<clips.size();++i) clips[i]=synthesize(static_cast<Cue>(i));
    }
    void clear() { voices={}; }
    void start(Cue cue,float level,Vec source,const Player& listener,float extraPath=0) {
        for (auto& v:voices) if (!v.active) {
            float path=distanceTo(source-listener.camera())+extraPath;
            v={true,cue,source,level,-int(path*sampleRate/343.f),spatialise(listener,source,level)};
            return;
        }
    }
    void mix(const Player& listener,Block& out) {
        std::array<float,frames*2> sum{};
        for (auto& v:voices) {
            if (!v.active) continue;
            const auto& clip=clips[static_cast<std::size_t>(v.cue)];
            Ears next=spatialise(listener,v.source,v.level);
            for (int i=0;i<frames;++i,++v.cursor) {
                if (v.cursor<0) continue;
                float f=float(i+1)/frames;
                for (int ch=0;ch<2;++ch) {
                    // Interpolate the ear delay to avoid sample jumps on turns.
                    float lag=v.ears.lag[ch]+(next.lag[ch]-v.ears.lag[ch])*f;
                    int whole=int(lag),index=v.cursor-whole;
                    auto read=[&](int j) { return j>=0 && j<int(clip.size()) ? float(clip[j]) : 0.f; };
                    float sample=std::lerp(read(index),read(index-1),lag-whole);
                    float filter=std::lerp(v.ears.filter[ch],next.filter[ch],f);
                    v.filtered[ch]+=filter*(sample-v.filtered[ch]);
                    float gain=v.ears.gain[ch]+(next.gain[ch]-v.ears.gain[ch])*f;
                    sum[2*i+ch]+=gain*v.filtered[ch];
                }
            }
            v.ears=next;
            if (v.cursor>=int(clip.size())+64) v.active=false;
        }
        for (std::size_t i=0;i<out.size();++i)
            out[i]=std::int16_t(std::clamp(sum[i],-32767.f,32767.f));
    }
};

// At most eight ticks elapse per pump, well below a 50-tick stride.
template<class Play>
void footfalls(const infantry::Depot& before,const infantry::Depot& now,Play play) {
    if(!before.active || !now.active || now.frozen) return;
    int a=before.units[0].phase,b=now.units[0].phase;
    if(a/50==b/50 || (b-a+1600)%1600>8) return;
    auto at=infantry::footprint(b/50).o;
    play(Cue::step,.46f,at);
}

// Only live transitions generate cues. Replaying simulation input is silent.
template<class Play>
void soundEvents(const Rifle& before,const Rifle& now,const Player& p,Play play) {
    Vec ear=p.camera(),right=p.viewRight(),up=p.viewUp();
    Vec receiver=ear+p.look()*.24f+right*.15f-up*.22f;
    if (now.shots>before.shots)
        play(Cue::shot,.74f,ear+p.look()*.72f+right*(.16f*(1-p.aim))-up*(.17f-.10f*p.aim));
    if (now.emptyClicks>before.emptyClicks) play(Cue::click,.4f,receiver);
    if (!before.loading && now.loading) play(Cue::release,.45f,receiver);
    if (before.loading && !now.loading && now.reserve<before.reserve) play(Cue::insert,.5f,receiver);
}

template<class Play>
void impactSounds(const Effects& events,int first,Play play) {
    for(int i=first;i<events.count;++i) {
        const auto& e=events.entries[i];
        Cue cue=e.type==Effect::blast ? Cue::blast : e.type==Effect::steel ? Cue::ring : Cue::thud;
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
} // namespace top::range
