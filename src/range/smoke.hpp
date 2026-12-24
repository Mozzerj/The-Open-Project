// surface_data.hpp and range.cpp use this file to prepare smoke density and lighting data for the renderer.
// It uses frame.hpp to describe a rendered frame independently of the graphics backend.
#pragma once
#include "frame.hpp"

namespace top::range {
// Rasterise the live carriers into one camera-independent optical field.
// The dry range has a single blast site. Multiple bursts share this grid.
struct SmokeGrid {
    static constexpr int side=48;
    struct Cell {
        float smoke{},dust{},soil{};
        bool operator==(const Cell&) const = default;
    };
    Vec origin{},size{};
    std::vector<Cell> cells;
    std::vector<ParticleSprite> sprites;
    static constexpr int index(int x,int y,int z) { return (z*side+y)*side+x; }
    static bool volumetric(const ParticleSprite& p) {
        auto kind=ParticleKind(int(p.style.x));
        return p.style.z>0 && (kind==ParticleKind::smoke || kind==ParticleKind::dust ||
                             kind==ParticleKind::soil);
    }
    static Vec radii(const ParticleSprite& p) {
        return {p.extent.x,p.extent.y,p.extent.x};
    }
    void build(std::span<const ParticleSprite> particles) {
        sprites.clear();
        bool any=false;
        Vec lo{},hi{};
        for(const auto& p:particles) {
            if(!volumetric(p)) {
                sprites.push_back(p);
                continue;
            }
            Vec a=p.point-radii(p),b=p.point+radii(p);
            if(!any) { lo=a; hi=b; any=true; }
            lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};
            hi={std::max(hi.x,b.x),std::max(hi.y,b.y),std::max(hi.z,b.z)};
        }
        cells.clear();
        if(!any) return;
        // Pad with vacuum so linear filtering cannot smear the box faces.
        Vec pad=(hi-lo)*(1.f/(side-2));
        origin=lo-pad;
        size=hi+pad-origin;
        cells.resize(side*side*side);
        for(const auto& p:particles) if(volumetric(p)) deposit(p);
    }
private:
    struct Axis {
        int begin,end;
        float start,step;
        Axis(float offset,float span,float radius) {
            float scale=side/span;
            begin=std::max(0,int((offset-radius)*scale));
            end=std::min(side,int((offset+radius)*scale)+1);
            step=1/(scale*radius);
            start=.5f*step-offset/radius;
        }
        float squared(int i) const { float t=start+i*step; return t*t; }
    };
    void deposit(const ParticleSprite& p) {
        Vec r=radii(p),v=p.point-origin;
        Axis x(v.x,size.x,r.x),y(v.y,size.y,r.y),z(v.z,size.z,r.z);
        auto kind=ParticleKind(int(p.style.x));
        // A widening parcel entrains air. Keep the outer edge continuous
        // when many parcels overlap and at the end of each lifetime.
        float mass=p.extent.z/(.42f+r.y);
        for(int k=z.begin;k<z.end;++k) for(int j=y.begin;j<y.end;++j) {
            float row=1-z.squared(k)-y.squared(j);
            if(row<=0) continue;
            for(int i=x.begin;i<x.end;++i) {
                float w=row-x.squared(i);
                if(w<=0) continue;
                auto& c=cells[index(i,j,k)];
                float density=w*w*mass;
                if(kind==ParticleKind::smoke) c.smoke+=density;
                else if(kind==ParticleKind::dust) c.dust+=density;
                else c.soil+=density;
            }
        }
    }
};
} // namespace top::range
