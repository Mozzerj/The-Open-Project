// Mission scripts query the same terrain and solid scenery as the vehicle
// solver. The stream index works beyond the current camera and Jolt cells.
// No actor, vehicle or hidden contact information crosses this boundary.
#pragma once
#include "world.hpp"
#include "meridia.hpp"

namespace top::range {
// A point gives the local surface. A square gives a conservative upper
// bound on the 2 m collision lattice and intersecting static obstacles.
inline float mapHeight(const World& world,Soil* soil,float x,float z,float radius) {
    auto ground=world.terrain;
    if(soil && soil->area.enabled()) ground.soil=soil;
    BindingScope scope(ground.snapshot ? ground.snapshot : installed);
    const auto* bed=ground.surveyBed;
    const float datum=ground.streamed && bed ? island::activeMap().roadLevel : 0;
    float high=ground.ground(x,z);
    auto sample=[&](float u,float v) {
        if(ground.streamed && bed)
            high=std::max(high,bed->level(u+ground.originX,v+ground.originZ)-datum);
    };
    sample(x,z);
    if(radius==0) return high;
    float left=x-radius,back=z-radius,right=x+radius,front=z+radius;
    int x0=int(std::floor(left/2))*2,z0=int(std::floor(back/2))*2;
    int x1=int(std::ceil(right/2))*2,z1=int(std::ceil(front/2))*2;
    const Cliff* previous=nullptr;
    const bool relief=bed && (bed->pages.side || !bed->bedDetails.empty());
    // A full square needs only the lattice nodes, not four interpolated
    // reads per node. Unmodified heights also bound downward wear.
    const bool lattice=!ground.track && (!ground.soil || !ground.soil->area.enabled());
    for(int j=z0;j<=z1;j+=2) for(int i=x0;i<=x1;i+=2) {
        high=std::max(high,lattice ? ground.node(i,j) : ground.ground(float(i),float(j)));
        if(relief && i<x1 && j<z1 && bed->centreCut(i,j)>0)
            high=std::max(high,ground.ground(float(i+1),float(j+1)));
        sample(float(i),float(j));
        if(!bed || (!bed->cliff && bed->faces.empty())) continue;
        // Replaced cliff cells can overhang their feet. All triangles
        // interpolate the two rims and the end profiles.
        auto cut=bed->wallAt(i+.5f,j+.5f);
        if(!cut || cut==previous) continue;
        previous=cut;
        auto rim=[&](const auto& edge){for(float h:edge) high=std::max(high,h);};
        rim(cut->toe); rim(cut->crest);
        for(auto& edge:cut->ends) rim(edge);
    }
    auto include=[&](const Box& b){
        if(b.lo.x<=right && b.hi.x>=left && b.lo.z<=front && b.hi.z>=back)
            high=std::max(high,b.hi.y);
    };
    for(const auto& b:world.solids) include(b);
    if(ground.landmarks)
        ground.landmarks->visit(left-26,back-26,right+26,front+26,[&](const Landmark& item){
            if(item.solid()) include(item.bounds);
        });
    if(bed && bed->rocks)
        bed->rocks->visit(left-24,back-24,right+24,front+24,[&](const RockBlock& rock){
            float r=std::hypot(rock.rx,rock.rz+std::abs(rock.shear));
            include({rock.base-Vec{r,0,r},rock.base+Vec{r,rock.height+std::abs(rock.tilt),r}});
        });
    return high;
}
}
