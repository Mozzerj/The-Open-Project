// Range and package tests use the production tyre or track footprint and
// soil law to isolate normal load from slip at one controlled contact.
#pragma once
#include "../src/range/vehicle.hpp"
#include "../src/range/soil.hpp"

inline bool contactLoadResponse(const top::range::VehicleSpec& spec) {
    using namespace top::range;
    auto press=[&](float mass,float slip) {
        float force=mass*9.81f/spec.count;
        ContactPatch patch{{},{0,0,1},spec.patchLength(force,false),spec.width,force,slip,.01f};
        SoilNode node;
        for(int i=0;i<50;++i)
            Soil::compress(node,materials()[int(SurfaceType::deep)],patch.pressure(),patch.seconds,patch.sliding);
        return node;
    };
    auto light=press(spec.dryKg,0);
    auto heavy=press(spec.dryKg*1.25f,0);
    auto spin=press(spec.dryKg,3);
    return light.depth>0 && heavy.depth>light.depth && !light.churn && !heavy.churn &&
           spin.churn>light.churn && spin.depth>light.depth;
}
