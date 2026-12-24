// koivu.hpp uses this file to move sediment across the shared height lattice.
// It uses temporary water and sediment buffers to separate flow from deposition.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace top::range::island {
// A short rainfall pass over the joined lattice. Water and suspended
// sediment travel together. Deposit all remaining sediment on drying.
inline void rain(std::vector<float>& h,int width,int steps) {
    struct Flow {float water{},silt{};};
    std::vector<Flow> current(h.size()),next(h.size());
    for(int step=0;step<steps;++step) {
        std::fill(next.begin(),next.end(),Flow{});
        for(int i=width+1;i<int(h.size())-width-1;++i) {
            if(i%width==0 || i%width==width-1) continue;
            auto [water,silt]=current[i];
            water+=.012f;
            int dest=i;
            for(int j:{i-1,i+1,i-width,i+width})
                if(h[j]+current[j].water<h[dest]+current[dest].water) dest=j;
            float drop=std::max(0.f,h[i]-h[dest]);
            float capacity=water*std::min(.28f,drop*.7f);
            float lift=std::min(.005f,(capacity-silt)*.4f);
            h[i]-=lift;
            next[dest].silt+=silt+lift;
            next[dest].water+=.77f*water;
        }
        for(int i=0;i<int(h.size());++i)
            if(i<width || i>=int(h.size())-width || i%width==0 || i%width==width-1)
                h[i]+=current[i].silt;
        current.swap(next);
    }
    for(size_t i=0;i<h.size();++i) h[i]+=current[i].silt;
}
}
