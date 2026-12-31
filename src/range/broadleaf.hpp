// The vegetation definition selects the birch leaf phase. TreeBuilder and
// both renderers share the same branch layout and four-view atlas footprint.
#pragma once
#include "math.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace top::range {
enum class Broadleaf { bare, summer, autumn };

// Golden-angle branches build an irregular ellipsoid around the bare trunk.
// The four projections rotate this same crown rather than reshuffling it.
template<class Emit>
inline void leafClusters(unsigned variant,Emit emit) {
    for(int j=0;j<28;++j) {
        float a=2.4f*j+.24f*std::sin(5.3f*j+variant),t=j/27.f;
        float shape=std::sqrt(std::max(0.f,1-(2*t-1)*(2*t-1)));
        float r=(.48f+1.81f*shape)*(.90f+.11f*std::sin(a*3+variant));
        float scale=1.03f+.43f*shape+.19f*std::sin(a*7);
        emit(j,Vec{std::cos(a)*r,3.47f+t*8.10f,std::sin(a)*r},scale);
    }
}

// At texture load, dress the package's bare crown in place. Preserve the
// trunk below the leaves. Regenerate only its two layers and their mipmaps.
// Alpha-weighted filtering avoids black fringes on the cutout silhouettes.
inline void dressBirch(unsigned char* pixels,int layers,Broadleaf phase) {
    if(phase==Broadleaf::bare) return;
    constexpr int side=256,plane=side*side;
    auto* colour=pixels+10*plane*4;
    auto* detail=colour+plane*4;
    std::vector<float> depth(plane,-10.f);
    unsigned seed=4271;
    auto random=[&] {seed=1664525u*seed+1013904223u;return float(seed>>8)/16777216;};
    for(int view=0;view<4;++view) {
        float a=view*.78539816f,c=std::cos(a),s=std::sin(a);
        leafClusters(0,[&](int,Vec p,float size) {
            // Project small overlapping sprays, retaining light on the upper
            // edge and darker occluded foliage under each branch.
            for(int i=0;i<18;++i) {
                float angle=i*2.4f,r=.85f*std::sqrt(i/18.f);
                float cx=32+8*(c*p.x+s*p.z+size*r*std::cos(angle));
                float cy=12.5f*(.5f+p.y+size*r*std::sin(angle));
                float radius=size*(.33f+.25f*random());
                float z=c*p.z-s*p.x+size*(.95f-r*r);
                float light=(.56f+.045f*p.y)*(.74f+random()*.42f);
                for(int y=std::max(0,int(cy-13*radius));y<=std::min(255,int(cy+13*radius));++y)
                    for(int x=std::max(1,int(cx-8*radius));x<=std::min(62,int(cx+8*radius));++x) {
                        float u=(x+.5f-cx)/(8*radius),v=(y+.5f-cy)/(12.5f*radius);
                        float h=1-u*u-v*v;
                        if(h<.42f*random()-.12f) continue;
                        int k=y*side+64*view+x;
                        float d=z+radius*h;
                        if(d<=depth[k]) continue;
                        depth[k]=d;
                        float shade=light*(.91f+.20f*v+.32f*random());
                        auto* col=colour+4*k;
                        col[0]=static_cast<unsigned char>(std::min(255.f,shade*(phase==Broadleaf::summer?65:187)));
                        col[1]=static_cast<unsigned char>(std::min(255.f,shade*(phase==Broadleaf::summer?115:134)));
                        col[2]=static_cast<unsigned char>(shade*(phase==Broadleaf::summer?44:37));
                        col[3]=255;
                        auto* normal=detail+4*k;
                        normal[0]=static_cast<unsigned char>(128+54*u);
                        normal[1]=static_cast<unsigned char>(128+54*v);
                        normal[2]=210;
                        normal[3]=static_cast<unsigned char>(120+94*v);
                    }
            }
        });
    }
    for(int n=side;n>1;n/=2) {
        pixels+=layers*n*n*4;
        auto* lower=pixels+10*n*n;
        for(int y=0;y<n;y+=2) for(int x=0;x<n;x+=2) {
            int k=y*n+x,o=y*(n/2)*2+x*2;
            std::array<unsigned,8> sum{};
            unsigned alpha=0;
            for(int i:{k,k+1,k+n,k+n+1}) {
                auto weight=colour[4*i+3];
                alpha+=weight;
                for(int j=0;j<4;++j) {
                    sum[j]+=colour[4*i+j]*weight;
                    sum[j+4]+=detail[4*i+j]*weight;
                }
            }
            for(int j=0;j<4;++j) {
                lower[o+j]=static_cast<unsigned char>(sum[j]/std::max(1u,alpha));
                lower[o+n*n+j]=static_cast<unsigned char>(sum[j+4]/std::max(1u,alpha));
            }
            lower[o+3]=static_cast<unsigned char>(std::min(255u,(alpha*11+20)/40));
        }
        colour=lower;
        detail=lower+n*n;
    }
}
}
