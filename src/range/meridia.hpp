// island_stream.cpp and survey.cpp use this file to sample the island lattice with the local road sector embedded.
// It uses koivu.hpp to combine survey relief, erosion and road detail into playable terrain.
#pragma once
#include "koivu.hpp"

namespace top::range::island {
// Embed the local road datum in the survey. This samples an immutable
// base lattice only. Mission soil edits stay with the live simulation.
struct Meridia {
    Plan plan;
    float roadLevel=survey(plan,float(plan.origin.x),float(plan.origin.z)).land.metres;
    float elevation(int x,int z) const {
        int u=x-plan.origin.x,v=z-plan.origin.z;
        int outside=std::max(std::abs(u),std::abs(v))-koivu::radius;
        if(outside<=0) return roadLevel+koivu::node(u,v);
        float base=survey(plan,float(x),float(z)).land.metres;
        if(outside>=edge) return base;
        float f=float(outside)/edge;
        float local=roadLevel+koivu::node(u,v);
        return local+(base-local)*f*f*(3-2*f);
    }
};
}
