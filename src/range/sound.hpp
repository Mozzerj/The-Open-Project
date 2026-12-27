// audio_events.hpp and audio_windows.hpp use this file to mix positioned sound events for the current listener.
// It uses session_assets.hpp to hold the selected visual resources and starting object data.
#pragma once
#include "session_assets.hpp"
#include "player.hpp"
#include <cstdint>
#include <vector>
#include <array>

namespace top::range {
enum class Cue { shot, release, insert, click, thud, ring, step, blast, machineGun, count };
constexpr int sampleRate=48000;
using Clip=std::vector<std::int16_t>;

// Build short mono samples once. The deterministic noise source is private
// to synthesis so playback cannot advance simulation or scene state.
inline Clip synthesize(Cue cue) {
    Clip samples(cue==Cue::blast ? sampleRate*2 : cue==Cue::shot || cue==Cue::ring ? 33600 : cue==Cue::machineGun ? 24000 : 12000);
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
        case Cue::machineGun: {
            // Compact belt-fed report. A sharp transient, falling pressure
            // pulse and diffuse return overlap across successive shots.
            float pulse=std::sin(6.2831853f*(76*t+1.1f*(1-decay(110))));
            v=(1.15f*n+.52f*high)*decay(265)+(.98f*pulse+2.8f*mid)*decay(52)
                +(.42f*mid+2.15f*low)*decay(11);
            if(t>.032f) v+=.26f*high*std::exp(-240*(t-.032f));
            for(int lag:{1531,3317,5879})
                if(int(i)>lag) v+=.13f*samples[i-lag]/16384.f;
            break;
        }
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
    float pan=std::clamp(dotAudio(unit,listener.earAxis()),-1.f,1.f);
    float behind=std::max(0.f,-dotAudio(unit,listener.gaze()));
    float below=std::max(0.f,-dotAudio(unit,listener.viewUp()));
    float gain=level*(1-.22f*behind)/(1+assets().rolloff*distance);
    Ears result;
    for (int ch=0;ch<2;++ch) {
        float side=ch ? pan : -pan;
        float shadow=std::max(0.f,-side);
        result.gain[ch]=gain*std::sqrt(.5f+.445f*side);
        result.lag[ch]=int(std::round(shadow*.00063f*sampleRate));
        result.filter[ch]=1/(1+3.8f*shadow+2.4f*behind+.7f*below+assets().absorption*distance);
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
        float pitch=1;
    };
    std::size_t dropped{};
    std::array<Voice,32> voices{};
    std::array<Clip,static_cast<std::size_t>(Cue::count)> clips;
public:
    static constexpr int frames=sampleRate/100;
    using Block=std::array<std::int16_t,2*frames>;
    Mixer() {
        for (std::size_t i=0;i<clips.size();++i) clips[i]=synthesize(static_cast<Cue>(i));
    }
    std::size_t droppedVoices() const { return dropped; }
    void clear() { voices={}; }
    bool start(Cue cue,float level,Vec source,const Player& listener,float extraPath=0,float pitch=1) {
        level*=assets().levels.at(size_t(cue==Cue::machineGun ? Cue::shot : cue));
        for (auto& v:voices) if (!v.active) {
            float path=distanceTo(source-listener.camera())+extraPath;
            v={true,cue,source,level,-int(path*sampleRate/343.f),spatialise(listener,source,level)};
            v.pitch=pitch;
            return true;
        }
        ++dropped;
        return false;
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
                    // Scale sample time after propagation and inter-ear delays.
                    float pos=(v.cursor-lag)*v.pitch;
                    int index=int(std::floor(pos));
                    auto read=[&](int j) { return j>=0 && j<int(clip.size()) ? float(clip[j]) : 0.f; };
                    float sample=std::lerp(read(index),read(index+1),pos-index);
                    float filter=std::lerp(v.ears.filter[ch],next.filter[ch],f);
                    v.filtered[ch]+=filter*(sample-v.filtered[ch]);
                    float gain=v.ears.gain[ch]+(next.gain[ch]-v.ears.gain[ch])*f;
                    sum[2*i+ch]+=gain*v.filtered[ch];
                }
            }
            v.ears=next;
            if ((v.cursor-64)*v.pitch>=float(clip.size())) v.active=false;
        }
        for (std::size_t i=0;i<out.size();++i)
            out[i]=std::int16_t(std::clamp(sum[i],-32767.f,32767.f));
    }
};
} // namespace top::range
