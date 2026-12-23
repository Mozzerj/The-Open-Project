#pragma once
#include "range_cues.hpp"
#include "frame.hpp"

namespace top::range {
// Dry, level Ridge fixture. Project the arrival onto the ground plane so
// the ejection bias is world-fixed even if the viewer turns or uses PiP.
struct DryBlast {
    static Vec outward(Vec incident) {
        float speed=std::sqrt(length2(incident.x,incident.z));
        if(speed<.001f) return {0,0,1};
        return {-incident.x/speed,0,-incident.z/speed};
    }
    static int count(std::int64_t ticks) {
        // Live prefixes of the vertex shader's lobes, longest-lived first.
        if(ticks<14) return 284;  // hot pockets
        if(ticks<90) return 264;  // heavy soil
        if(ticks<108) return 244; // fine sprays
        if(ticks<260) return 164; // ballistic debris
        if(ticks<305) return 92;  // ground dust
        return 48;                // lofted smoke
    }
};

// One instance per contact. Build once per displayed frame, independent of
// the number of camera passes. Only active instances survive the next update.
class Effects {
    struct Instance {
        Vec point;
        std::int64_t born;
        Response response;
        float seed;
        Vec outward;
    };
    ContactReader reader;
    std::vector<Instance> active;
    EffectFrame frame;
public:
    const EffectFrame& update(ContactView log) {
        if(reader.changed(log)) active.clear();
        auto arrivals=reader.read(log);
        auto ordinal=log.entries.size()-arrivals.size();
        for(const Impact& hit:arrivals) {
            // Stable across replay, differing frame rates and simultaneous hits.
            auto key=std::uint32_t(hit.born)*7919u+std::uint32_t(ordinal++)*104729u;
            auto response=responseFor(hit);
            if(response==Response::body) continue;
            Vec outward=response==Response::blast ? DryBlast::outward(hit.incident) : Vec{};
            active.push_back({hit.point,hit.born,response,float(key&0xfffffu),outward});
        }
        frame.particles.clear();
        frame.lights.clear();
        std::size_t keep=0;
        for(auto e:active) {
            auto ticks=log.tick-e.born;
            bool blast=e.response==Response::blast;
            if(ticks>=(blast ? 600 : 120)) continue;
            float age=ticks*.01f;
            active[keep++]=e;
            auto recipe=blast ? ParticleRecipe::blast :
                        e.response==Response::metal ? ParticleRecipe::sparks : ParticleRecipe::dust;
            if(blast && ticks<25)
                frame.lights.push_back({e.point+e.outward*.38f,std::exp(-age*28)});
            frame.particles.push_back({e.point,blast ? e.seed : float(e.born%977),age,
                                       recipe,blast ? DryBlast::count(ticks) : 27,e.outward});
        }
        active.resize(keep);
        return frame;
    }
};
} // namespace top::range
