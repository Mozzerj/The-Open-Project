#pragma once
#include "soil.hpp"
#include "mesh.hpp"

namespace top::range {
// Keep coarse triangles on unmodified squares and use the collision
// diagonal throughout. A shared edge with any edits refines both sides.
struct SoilView {
    using Vertices=std::vector<infantry::BodyVertex>;
    struct Section { unsigned revision{}; Vertices mesh; };
    std::vector<Section> sections;
    static void build(Vertices& mesh,const Soil& soil,int k) {
        mesh.clear();
        const auto& area=soil.area;
        int ox=k%area.columns*80,oz=k/area.columns*80;
        float material=float(20+int(area.surfaces[k]));
        auto append=[&](int x,int z) {
            auto n=soil.node(x,z);
            Vec p={area.x+x*.1f,-.001f*n.depth,area.z+z*.1f};
            mesh.push_back({p,{1-.00018f*n.packing-.00022f*n.churn,1,1},material,{}});
        };
        auto quad=[&](int x,int z,int step) {
            append(x,z); append(x+step,z+step); append(x+step,z);
            append(x,z); append(x,z+step); append(x+step,z+step);
        };
        for(int z=oz;z<oz+80;z+=10) for(int x=ox;x<ox+80;x+=10) {
            bool changed=false;
            if(soil.changed.contains(k)) for(int j=z;!changed && j<=z+10;++j)
                for(int i=x;i<=x+10;++i) if(soil.node(i,j)!=SoilNode{}) { changed=true; break; }
            if(!changed) quad(x,z,10);
            else for(int j=z;j<z+10;++j) for(int i=x;i<x+10;++i) quad(i,j,1);
        }
    }
    bool update(const Soil* soil) {
        std::size_t count=soil ? soil->area.surfaces.size() : 0;
        bool dirty=count!=sections.size();
        sections.resize(count);
        for(int i=0;i<int(count);++i) {
            auto it=soil->changed.find(i);
            unsigned version=it==soil->changed.end() ? 0 : it->second.revision;
            auto& s=sections[i];
            if(s.mesh.empty() || version!=s.revision) {
                build(s.mesh,*soil,i);
                s.revision=version;
                dirty=true;
            }
        }
        return dirty;
    }
};
}
