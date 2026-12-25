// Landscape workers append static detail to each patch for both renderers.
// Shapes supplies shared primitives. Landmarks owns positions and solid bounds,
// so switching to a distant silhouette never changes physical obstacles.
#pragma once
#include "landmarks.hpp"
#include "shapes.hpp"

namespace top::range::island {
inline void drawLandmark(MeshBuilder& out,const Landmark& item,int width) {
    auto p=item.centre(),a=item.bounds.lo,b=item.bounds.hi,span=b-a;
    auto kind=item.form;
    auto tint=rgb(item.colour);
    bool close=width<=128;
    auto crown=[&](float y,float r,float peak) {
        Vec top{p.x,peak,p.z},last{p.x+r,y,p.z};
        int sides=close ? 7 : 4;
        for(int i=1;i<=sides;++i) {
            float f=6.2831853f*i/sides;
            Vec next{p.x+r*std::cos(f),y,p.z+r*std::sin(f)};
            out.tri(last,top,next,tint);
            last=next;
        }
    };
    if(kind==Form::pine || kind==Form::broad) {
        float h=span.y;
        if(close) out.box(p.x,a.y,p.z,span.x,.82f*h,span.z,0x544137);
        if(kind==Form::pine) {
            crown(a.y+h*.21f,h*.21f,b.y);
            if(close) crown(a.y+h*.46f,h*.16f,b.y+.2f);
        } else {
            crown(a.y+h*.73f,h*.31f,b.y);
            if(close) crown(a.y+h*.73f,h*.31f,a.y+h*.43f);
        }
        return;
    }
    if(kind==Form::rock || kind==Form::shrub) {
        if(close) crown(a.y+.12f,span.x*.62f,b.y);
        if(width<=64 && kind==Form::shrub) {
            for(int i=-4;i<=4;++i) {
                Vec root{p.x+.38f*i,a.y+.28f,p.z+.6f*std::sin(float(i)*4)};
                out.tri(root,root+Vec{.17f,.48f,.07f},root+Vec{.12f,0,0},tint);
            }
        }
        return;
    }
    out.box(p.x,a.y,p.z,span.x,span.y,span.z,item.colour);
    if(!close || kind==Form::hedge || kind==Form::container) return;
    if(kind==Form::house || kind==Form::barracks) {
        Vec u{b.x,b.y,a.z},v{a.x,b.y,b.z},w{a.x,b.y,a.z};
        Vec l{a.x,b.y+1.65f,p.z},r{b.x,l.y,p.z};
        auto roof=rgb(kind==Form::house ? 0x653e32 : 0x34392e);
        out.quad(w,l,r,u,roof); out.quad(l,v,b,r,roof);
        out.tri(w,v,l,tint); out.tri(u,r,b,tint);
        for(float y=b.y-1.8f;y>a.y+.8f;y-=3)
            for(float x=a.x+2;x<b.x-1;x+=3)
                for(float z:{a.z,b.z}) out.box(x,y,z,1.3f,1.25f,.11f,0x334049);
        out.box(p.x,b.y-3,a.z,1.4f,2.35f,.15f,0x48382c);
    } else if(kind==Form::tower) {
        out.box(p.x,b.y-3,p.z,span.x+2,2.6f,span.z+2,0x374858);
    } else {
        out.box(p.x,b.y,p.z,span.x+.7f,.45f,span.z+.7f,0x4d5152);
        out.box(p.x,a.y,p.z-span.z*.5f,span.x*.74f,span.y*.83f,.24f,0x444947);
    }
}
}
