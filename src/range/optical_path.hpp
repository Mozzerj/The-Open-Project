// AI, disclosure, mission sensors and rangefinding sample the same air.
// Keep the weather profile for one eye while testing multiple targets.
#pragma once
#include "atmosphere.hpp"
#include "air_state.hpp"

namespace top::range {
struct OpticalScene {
    const AirState* parcels{};
    const Weather* weather{};
    std::int64_t ticks{};
    struct View {
        const AirState* parcels;
        Atmosphere sky;
        Vec eye;
        float transmission(Vec end,float response) const {
            float local=parcels?parcels->transmission(eye,end,response):1.f;
            return sky.enabled()?local*sky.transmission(eye,end,response):local;
        }
    };
    View from(Vec eye) const {return {parcels,atmosphere(weather,ticks,eye),eye};}
};
}
