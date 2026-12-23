#pragma once
#include "range_cues.hpp"
#include "frame.hpp"

namespace top::range {
// One instance per contact. Build once per displayed frame, independent of
// the number of camera passes. Only active instances survive the next update.
class Effects {
    struct Instance {
        Vec point;
        std::int64_t born;
        Response response;
    };
    ContactReader reader;
    std::vector<Instance> active;
    EffectFrame frame;
public:
    const EffectFrame& update(ContactView log) {
        if(reader.changed(log)) active.clear();
        for(const Impact& hit:reader.read(log)) {
            auto response=responseFor(hit);
            if(response!=Response::body) active.push_back({hit.point,hit.born,response});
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
            frame.particles.push_back({e.point,float(e.born%977),age,recipe,blast ? 228 : 27});
            if(blast && ticks<25) frame.lights.push_back({e.point,std::exp(-age*24)});
        }
        active.resize(keep);
        return frame;
    }
};
} // namespace top::range
