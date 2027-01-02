// frame.hpp and presentation.hpp use this file to rebuild visible mesh patches affected by terrain deformation.
// It uses soil.hpp to accumulate wheel and foot pressure into sparse terrain changes.
#pragma once
#include "soil.hpp"
#include "mesh.hpp"
#include "../batch.hpp"
#include <memory>

namespace top::range {
// Fine cells use the collision diagonal. Distant edited cells keep every
// edge sample so that transitions between resolutions cannot open cracks.
struct SoilView {
    using Vertices=std::vector<infantry::BodyVertex>;
    struct Base { float elevation{}; Vec blend{}; bool valid{}; };
    struct Section {
        unsigned revision{};
        bool coarse{};
        Vertices mesh;
        uint64_t generation{};
        std::vector<Base> samples;
    };
    uint64_t generation{};
    SoilArea cachedArea;
    std::unique_ptr<Batch> workers;
    std::vector<int> rebuild;
    std::vector<Section> sections;
    static void build(Section& section,const Soil& soil,int k,bool coarse) {
        auto& mesh=section.mesh;
        if(soil.changed.contains(k) && section.samples.empty()) section.samples.resize(81*81);
        mesh.clear();
        const auto& area=soil.area;
        int ox=k%area.columns*80,oz=k/area.columns*80;
        float material=area.relief ? 13.f : area.classify ? 35.f : float(20+int(area.surfaces[k]));
        bool mineral=material>=20 && material<32;
        auto append=[&](int x,int z) {
            Base temporary;
            auto& sample=section.samples.empty() ? temporary : section.samples[(z-oz)*81+x-ox];
            auto n=soil.node(x,z);
            Vec p={area.x+x*.1f,0,area.z+z*.1f};
            if(!sample.valid) sample.elevation=area.base(x,z);
            p.y=sample.elevation-.001f*n.depth;
            auto& blend=sample.blend;
            if(area.classify && !sample.valid) {
                auto type=area.material(std::min(p.x,float(area.x+8*area.columns)-.001f),
                                        std::min(p.z,float(area.z+8*area.rows)-.001f));
                blend={float(type==SurfaceType::snow),area.relief && type==SurfaceType::wet ? .57f : float(type==SurfaceType::deep),
                       float(type==SurfaceType::gravel || type==SurfaceType::dirt)};
            }
            sample.valid=true;
            auto detail=blend;
            if(soil.weather.layout && area.classify) detail.x=n.snow/90.f;
            if(area.classify) detail.z=std::max(detail.z,n.wear());
            float wear=.00018f*n.packing+.00022f*n.churn;
            mesh.push_back({p,{mineral ? 1.f : 1-wear,1,1},
                            mineral ? terrainMaterial(material,n.snow,wear) : material,detail});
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
    unsigned epoch{};
    bool update(const Soil* soil,Vec eye={}) {
        std::size_t count=soil ? soil->area.surfaces.size() : 0;
        bool dirty=count!=sections.size();
        if(soil && (epoch!=soil->restoreEpoch || cachedArea!=soil->area)) {
            epoch=soil->restoreEpoch;
            cachedArea=soil->area;
            sections.clear();
            dirty=true;
        }
        sections.resize(count);
        rebuild.clear();
        for(int i=0;i<int(count);++i) {
            auto it=soil->changed.find(i);
            unsigned version=it==soil->changed.end() ? 0 : it->second.revision;
            auto& s=sections[i];
            auto& a=soil->area;
            float d2=length2(eye.x-(a.x+8*(i%a.columns)+4),eye.z-(a.z+8*(i/a.columns)+4));
            bool coarse=version && d2>(s.coarse ? 36*36 : 44*44);
            if(s.mesh.empty() || version!=s.revision || coarse!=s.coarse) {
                rebuild.push_back(i);
                s.generation=++generation;
                s.coarse=coarse;
                s.revision=version;
                dirty=true;
            }
        }
        auto buildSection=[&,&snapshot=installed](size_t j) {
            BindingScope scope(snapshot);
            int i=rebuild[j];
            build(sections[i],*soil,i,sections[i].coarse);
            return true;
        };
        if(rebuild.size()>=8 && std::thread::hardware_concurrency()>=4) {
            if(!workers) workers=std::make_unique<Batch>(2,SIZE_MAX);
            if(!workers->run(rebuild.size(),buildSection).success)
                throw std::runtime_error("Terrain build failed");
        } else for(size_t j=0;j<rebuild.size();++j) buildSection(j);
        return dirty;
    }
};
}
