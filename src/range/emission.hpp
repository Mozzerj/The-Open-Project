// SessionAssets pins these compiled public emitter values. The mission clock
// drives flare motion for headless queries and both renderers without integration.
#pragma once
#include "impact_material.hpp"
#include "air_profiles.hpp"
#include <cstdint>
#include <vector>
namespace top::range {
struct Emission {
    Vec rgb{1,.26f,.045f};
    float radius=.012f, power=5, shutter=.003f, halo=2, light=0, range=5;
    int delay=0, duration=80;
    float gravity=9.81f, drag=0, drift=0, speed=6, bounce=.35f, spread=.7f;
    int trails=0;
    float interval=.045f, smoke=.08f;
    bool enabled=true;
};
struct FlareLaunch {
    Emission spec;
    Vec origin,velocity;
    std::int64_t tick;
    // Analytic linear drag. Wind is the mission's shared prevailing velocity.
    Vec location(float t,Vec wind) const {
        float k=spec.drag, s=k>0 ? -std::expm1(-k*t)/k : t;
        float drop=k*t>.001f ? (t-s)/k : t*t*(.5f-k*t/6);
        return origin+velocity*s+wind*(spec.drift*t)-Vec{0,spec.gravity*drop,0};
    }
    float brightness(float age) const {
        return spec.enabled && age>=0 ? saturate((spec.duration*.01f-age)*800/spec.duration) : 0;
    }
};
struct EmitterSet {
    AirProfiles air;
    Reactions impacts;
    Emission sparks{},tracer{};
    std::vector<Emission> ammunition;
    std::vector<FlareLaunch> launches;
    int burstLimit=512,sparkCount=26;
    bool vehicleMetal=true,wheelMetal=false;
    EmitterSet() { sparks.duration=27; sparks.shutter=.009f; sparks.radius=.007f; }
    const Emission& round(unsigned token) const {
        return token && token<=ammunition.size()?ammunition[token-1]:tracer;
    }
};
}
