// presentation.hpp uses this file to render movable objects from their current physical transforms.
// It uses loose_view.hpp to place worn, dropped and airborne objects into the world view.
#pragma once
#include "loose_view.hpp"
#include "physical_objects.hpp"

namespace top::range {
inline Mesh objectModel(const PhysicalObject& o) {
    infantry::Model model;
    auto h=o.half;
    constexpr unsigned steel=0x4a5052,edge=0x2b3032,alloy=0x969997;
    if(o.has(hinged)) {
        model.box({},h*2,0x506569);
        for(float s:{-1.f,1.f}) {
            float z=s*(h.z+.003f);
            for(float x:{h.x-.036f,.036f-h.x}) model.box({x,0,z},{.064f,2*h.y,.007f},steel);
            for(float y:{.98f,-.16f,-.98f}) model.box({0,y,z},{1,.08f,.009f},steel);
            model.box({h.x-.105f,-.06f,z},{.068f,.21f,.012f},edge);
            model.box({h.x-.105f,-.04f,z+s*.023f},{.029f,.029f,.047f},alloy);
            model.box({h.x-.165f,-.04f,z+s*.046f},{.144f,.024f,.023f},alloy);
            model.box({h.x-.105f,-.117f,z+s*.009f},{.026f,.022f,.007f},o.locked ? 0xb5573e : alloy);
        }
    } else {
        unsigned paint=o.has(storage) ? 0x555d3d : o.has(throwable) ? 0x646443 : 0x475353;
        model.box({},h*2,paint);
        model.box({0,h.y*.68f,0},{2*h.x+.009f,.014f,2*h.z+.009f},edge);
        model.box({0,h.y*.84f,0},{2*h.x+.012f,h.y*.26f,2*h.z+.012f},paint);
        for(float s:{-1.f,1.f}) {
            for(float x:{-.68f*h.x,.68f*h.x}) {
                model.box({x,0,s*h.z},{h.x*.13f,2*h.y,.019f},edge);
                model.box({x,h.y*.62f,s*(h.z+.012f)},{h.x*.16f,h.y*.39f,.018f},alloy);
                model.box({x,h.y,0},{h.x*.13f,.016f,h.z*2},edge);
            }
            model.box({s*h.x,0,0},{.016f,h.y*.52f,h.z*.97f},edge);
            model.box({s*(h.x+.015f),0,0},{.027f,.029f,h.z*.86f},steel);
            model.box({0,0,s*(h.z+.003f)},{.55f*h.x,.38f*h.y,.006f},0xbba477);
            for(int i=0;i<3;++i)
                model.box({0,(i-1)*.081f*h.y,s*(h.z+.007f)},{(.4f-.06f*i)*h.x,.029f*h.y,.003f},steel);
        }
    }
    return std::move(model.part.mesh);
}
} // namespace top::range
