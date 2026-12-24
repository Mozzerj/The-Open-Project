#pragma once
#include "soil.hpp"
#include "mesh.hpp"

namespace top::range {
// Fine cells use the collision diagonal. Distant edited cells keep every
// edge sample so that transitions between resolutions cannot open cracks.
struct SoilView {
    using Vertices=std::vector<infantry::BodyVertex>;
    struct Section { unsigned revision{}; bool coarse{}; Vertices mesh; };
    std::vector<Section> sections;
    static void build(Vertices& mesh,const Soil& soil,int k,bool coarse=false) {
        mesh.clear();
        const auto& area=soil.area;
        int ox=k%area.columns*80,oz=k/area.columns*80;
        float material=area.classify ? 35.f : float(20+int(area.surfaces[k]));
        auto append=[&](int x,int z) {
            auto n=soil.node(x,z);
            Vec p={area.x+x*.1f,area.base(x,z)-.001f*n.depth,area.z+z*.1f};
            Vec blend{};
            if(area.classify) {
                auto type=area.material(std::min(p.x,float(area.x+8*area.columns)-.001f),
                                        std::min(p.z,float(area.z+8*area.rows)-.001f));
                blend={float(type==SurfaceType::snow),float(type==SurfaceType::deep),
                       float(type==SurfaceType::gravel || type==SurfaceType::dirt)};
            }
            mesh.push_back({p,{1-.00018f*n.packing-.00022f*n.churn,1,1},material,blend});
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
            else if(coarse) {
                for(int i=0;i<10;++i) {
                    append(x+5,z+5); append(x+i+1,z); append(x+i,z);
                    append(x+5,z+5); append(x,z+i); append(x,z+i+1);
                    append(x+5,z+5); append(x+i,z+10); append(x+i+1,z+10);
                    append(x+5,z+5); append(x+10,z+i+1); append(x+10,z+i);
                }
            } else for(int j=z;j<z+10;++j) for(int i=x;i<x+10;++i) quad(i,j,1);
        }
    }
    bool update(const Soil* soil,Vec eye={}) {
        std::size_t count=soil ? soil->area.surfaces.size() : 0;
        bool dirty=count!=sections.size();
        sections.resize(count);
        for(int i=0;i<int(count);++i) {
            auto it=soil->changed.find(i);
            unsigned version=it==soil->changed.end() ? 0 : it->second.revision;
            auto& s=sections[i];
            auto& a=soil->area;
            float d2=length2(eye.x-(a.x+8*(i%a.columns)+4),eye.z-(a.z+8*(i/a.columns)+4));
            bool coarse=version && d2>(s.coarse ? 36*36 : 44*44);
            if(s.mesh.empty() || version!=s.revision || coarse!=s.coarse) {
                build(s.mesh,*soil,i,coarse);
                s.coarse=coarse;
                s.revision=version;
                dirty=true;
            }
        }
        return dirty;
    }
};
}
