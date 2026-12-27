// Both renderers consume one instance per local volume. World-space bounds
// never stretch with source separation. The opaque depth clips each chord.
#pragma once
#include "frame.hpp"
namespace top::range {
struct SmokeGrid {
    std::vector<ParticleSprite> cells,sprites;
    void build(std::span<const ParticleSprite> particles,Vec eye={}) {
        cells.clear();
        sprites.clear();
        for(auto& p:particles) {
            auto kind=ParticleKind(int(p.style.x));
            if(kind==ParticleKind::volume) {cells.push_back(p);continue;}
            if(p.style.z<=0 || (kind!=ParticleKind::smoke && kind!=ParticleKind::dust && kind!=ParticleKind::soil)) {
                sprites.push_back(p);
                continue;
            }
            // Short cosmetic bursts share the renderer without granting cover.
            Vec tint=kind==ParticleKind::dust?Vec{.87f,.78f,.64f}:
                     kind==ParticleKind::soil?Vec{.52f,.395f,.265f}:Vec{.6f,.59f,.565f};
            float k=p.extent.z/(.42f+p.extent.y);
            cells.push_back({p.point,tint,{},{p.extent.x,p.extent.y,p.extent.x},{14,k,.55f}});
        }
        // Stable tie break prevents colour swaps between the two projections.
        std::sort(cells.begin(),cells.end(),[&](auto& a,auto& b){
            Vec u=a.point-eye,v=b.point-eye;
            float x=infantry::dot(u,u),y=infantry::dot(v,v);
            if(x!=y) return x>y;
            return a.style.y<b.style.y;
        });
    }
};
}
