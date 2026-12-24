// koivu.hpp uses this file to sample the winter road and its surface conditions.
// It uses world.hpp to resolve movement and terrain queries against static and live obstacles.
#pragma once
#include "world.hpp"
#include "session_assets.hpp"

namespace top::range::finland {
// The central 32 m corridor is deformable. Return to the static mesh
// elevation at every outer edge, including the two turning clearings.
inline float track(float z) {
    float t=z-resources.roadStart;
    return (resources.bend*std::sin(.038f*t)+resources.secondary*std::sin(.088f*t))*saturate((t-10)/30);
}
inline float verge(float x,float z) { return std::abs(x-track(z)); }
inline float section(int i,int j) {
    float x=float(i),z=float(j),d=verge(x,z);
    float fade=saturate((16-std::abs(x))*.5f)*saturate((176-std::abs(z))*.5f);
    float ditch=std::max(0.f,1-std::abs(d-4.8f)*.86f);
    float rut=std::max(0.f,1-std::abs(d-1.2f)*1.28f);
    return fade*(.14f*std::sin(z*.074f)+.18f*saturate((d-2.3f)*.8f)-.35f*ditch-.065f*rut);
}
inline float node(int x,int z) {
    if(std::abs(x)<=16 && std::abs(z)<=176) return section(x,z);
    float edge=float(std::max(std::abs(x)-16,std::abs(z)-176));
    return saturate(edge/18)*(3.7f+2.4f*std::sin(x*.108f+z*.045f)+
        1.6f*std::cos(z*.136f-x*.05f)+.41f*std::sin(x*.69f-z*.45f)+edge*.025f);
}
inline SurfaceType material(float x,float z) {
    float d=verge(x,z);
    if(d>3.12f+.42f*std::sin(.83f*z+x)) return SurfaceType::snow;
    if(d>2.45f) return SurfaceType::dirt;
    if(z<-151 || z>164) return SurfaceType::gravel;
    if(std::abs(d-1.2f)<.59f && std::sin(z*.29f)>.8f) return SurfaceType::deep;
    return d<.58f || std::cos(z*.14f)>.57f ? SurfaceType::wet : SurfaceType::mud;
}
}
