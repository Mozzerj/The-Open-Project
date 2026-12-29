// Both renderers consume one instance per local volume. World-space bounds
// never stretch with source separation. The opaque depth clips each chord.
#pragma once
#include "frame.hpp"
namespace top::range {
struct SmokeGrid {
    std::vector<ParticleSprite> cells,sprites;
    bool softSprites{};
    // Discard only parcels outside both projections, before sorting and
    // uploading. The authoritative state and sensor queries remain intact.
    struct Frustum {
        Vec eye,forward,right,up;
        float halfY,aspect;
        Frustum(const Player& p,float zoom,float shape) : eye(p.renderEye()),forward(p.gaze()),
            right(p.earAxis()),up(infantry::cross(right,forward)),halfY(.62f/zoom),aspect(shape) {}
        bool outside(const ParticleSprite& c) const {
            Vec d=c.point-eye;
            float r=std::max({c.extent.x,c.extent.y,c.extent.z,.001f});
            float farZ=infantry::dot(d,forward)+r;
            return farZ<=0 || std::abs(infantry::dot(d,right))>r+farZ*halfY*aspect ||
                   std::abs(infantry::dot(d,up))>r+farZ*halfY;
        }
    };
    void build(std::span<const ParticleSprite> particles,Vec eye={},const Frustum* bounds=nullptr) {
        cells.clear();
        sprites.clear();
        softSprites=false;
        for(auto& p:particles) {
            auto kind=ParticleKind(int(p.style.x));
            if(kind==ParticleKind::volume) {cells.push_back(p);continue;}
            if(p.style.z<=0 || (kind!=ParticleKind::smoke && kind!=ParticleKind::dust && kind!=ParticleKind::soil)) {
                // Clods, sparks and marks exit the sprite shader before
                // the soft fade. Keep spray, flash and unknown soft styles.
                if(p.style.z>.5f && kind!=ParticleKind::clod && kind!=ParticleKind::spark &&
                   kind!=ParticleKind::mark) softSprites=true;
                sprites.push_back(p);
                continue;
            }
            // Short cosmetic bursts share the renderer without granting cover.
            Vec tint=kind==ParticleKind::dust?Vec{.87f,.78f,.64f}:
                     kind==ParticleKind::soil?Vec{.52f,.395f,.265f}:Vec{.6f,.59f,.565f};
            float k=p.extent.z/(.42f+p.extent.y);
            cells.push_back({p.point,tint,{},{p.extent.x,p.extent.y,p.extent.x},{14,k,.55f}});
        }
        if(bounds) std::erase_if(cells,[&](const auto& c){return bounds->outside(c);});
        // Stable tie break prevents colour swaps between the two projections.
        std::sort(cells.begin(),cells.end(),[&](auto& a,auto& b){
            Vec u=a.point-eye,v=b.point-eye;
            float x=infantry::dot(u,u),y=infantry::dot(v,v);
            if(x!=y) return x>y;
            return a.style.y<b.style.y;
        });
    }
    void prepare(const RenderFrame& f,float aspect) {
        const auto& p=f.player;
        float zoom=p.observing ? (f.pip ? std::min(p.viewScale(),Player::zoom) : Player::zoom) : p.viewScale();
        Frustum bounds(p,zoom,aspect);
        build(f.fx.particles,bounds.eye,&bounds);
        // A plume is composited after weather. Estimate the intervening air
        // once at its centre, shared by both views. Mode 10 has no velocity.
        if(!cells.empty() && assets().volume.enabled) {
            auto sky=f.atmosphereView();
            for(auto& c:cells)
                c.velocity.x=1-sky.transmission(bounds.eye,c.point,assets().emitters.air.visible);
        }
    }
    bool visible(const Player& view,float zoom,float aspect) const {
        Frustum bounds(view,zoom,aspect);
        return std::any_of(cells.begin(),cells.end(),[&](const auto& c){return !bounds.outside(c);});
    }
    bool needsDepth(const EffectFrame& fx,bool visibleVolume) const {
        return fx.soft && (visibleVolume || softSprites || fx.hot[3]>0);
    }
};
}
