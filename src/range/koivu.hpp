// meridia.hpp and scene.hpp use this file to combine survey relief, erosion and road detail into playable terrain.
// It uses finland.hpp to sample the winter road and its surface conditions.
#pragma once
#include "finland.hpp"
#include "island.hpp"
#include "erosion.hpp"

namespace top::range::koivu {
constexpr int radius=512;
inline float channel(float z) {
    return assets().channel+24*std::sin(z*.021f)+9*std::sin(z*.047f)+2*std::cos(z*.13f);
}
inline float bank(float x,float z) {return std::abs(x-channel(z))*(24.f/assets().streamWidth);}
inline float road(float z) {
    float extension=std::max(std::abs(z)-166.f,0.f);
    return finland::track(z)+assets().extension*std::sin(.028f*extension)*saturate(extension/40);
}
inline float verge(float x,float z) {return std::abs(x-road(z));}
inline float bed(int x,int z) {
    float d=verge(float(x),float(z));
    float ditch=std::max(0.f,1-std::abs(d-4.6f)*.84f);
    float rut=std::max(0.f,1-std::abs(d-1.18f)*1.18f);
    float slope=.115f*std::sin(.061f*z)+.063f*std::cos(.13f*z);
    return saturate((16-std::abs(x))*.5f)*saturate((480-std::abs(z))*.5f)*
        (slope+.18f*saturate((d-2.7f)*.7f)-assets().ditch*ditch-assets().rut*rut);
}
inline SurfaceType material(float x,float z) {
    auto d=verge(x,z);
    if(d>3.3f+.38f*std::sin(.52f*z+x)) return SurfaceType::snow;
    if(d>2.48f) return SurfaceType::dirt;
    if(std::abs(z-assets().roadStart)<13 || std::abs(z)>456) return SurfaceType::gravel;
    if(std::abs(d-1.18f)<.56f && std::sin(.29f*z)>.84f) return SurfaceType::deep;
    return d<.6f || std::cos(.112f*z)>.52f ? SurfaceType::wet : SurfaceType::mud;
}
inline float relief(int x,int z) {
    if(std::abs(x)<=16 && std::abs(z)<=480) return bed(x,z);
    float outside=float(std::max(std::abs(x)-16,std::abs(z)-480));
    float d=bank(float(x),float(z));
    float h=13+6*std::sin(x*.027f+z*.013f)+5*std::cos(z*.034f-x*.014f)
           +1.7f*std::sin(x*.081f+z*.065f)+.36f*std::cos(x*.31f-z*.19f);
    // Incise shallow branching grooves along the local fall line.
    float across=z+.45f*x+1.8f*std::sin(.15f*x+.035f*z);
    float crease=std::max(0.f,1-3*std::abs(std::sin(.24f*across)));
    h-=.46f*crease*crease;
    h*=saturate(outside/90);
    // A shallow channel with an irregular bank and a level water surface.
    float bankRise=saturate((d-2.8f)/31);
    float shore=-1.62f+(h+1.62f)*bankRise*bankRise*(3-2*bankRise);
    return saturate(outside/4)*shore;
}
struct Sector {
    static constexpr int width=radius+1;
    std::vector<float> samples=std::vector<float>(width*width);
    Sector() {
        island::Plan plan;
        auto origin=plan.origin;
        island::Stream stream(plan.half);
        for(int j=-2;j<2;++j) {
            auto key=[&](int i){return island::Key{origin.x/256+i,origin.z/256+j};};
            for(int i=-2;i<2;++i) stream.request(key(i),[origin](int x,int z){
                return relief(x-origin.x,z-origin.z);
            });
            for(int i=-2;i<2;++i) {
                auto page=stream.read(key(i),true);
                for(int z=0;z<=256;z+=2) for(int x=0;x<=256;x+=2)
                    samples[((j+2)*128+z/2)*width+(i+2)*128+x/2]=page->at(x,z);
                stream.release(key(i));
            }
        }
        auto eroded=samples;
        island::rain(eroded,width,10);
        for(int j=0;j<width;++j) for(int i=0;i<width;++i) {
            int x=i*2-radius,z=j*2-radius,k=j*width+i;
            float blend=saturate((std::max(std::abs(x)-16,std::abs(z)-480)-2)/8.f);
            samples[k]+=blend*(eroded[k]-samples[k]);
        }
    }
    float at(int x,int z) const {
        int u=std::clamp(x+radius,0,2*radius),v=std::clamp(z+radius,0,2*radius);
        return samples[v/2*width+u/2];
    }
};
inline float node(int x,int z) {
    if(installed && installed->sector) return installed->sector->at(x,z);
    static const Sector sector;
    return sector.at(x,z);
}
}
