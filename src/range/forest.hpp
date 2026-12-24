#pragma once
#include "shapes.hpp"
#include <memory>

namespace top::range {
struct Tree {
    Vec root;
    float scale,angle;
    int species;
};
using Forest=std::shared_ptr<const std::vector<Tree>>;

// Reusable meshes at unit scale. Tiered whorls for spruce, higher open
// crowns for pine, and forked bare branches for birch.
inline Mesh treeModel(int species,bool distant) {
    MeshBuilder m;
    bool birch=species==2,pine=species==1;
    float height=birch ? 12.f : pine ? 18.f : 15.f;
    auto radial=[](float a,float y,float r){return Vec{r*std::cos(a),y,r*std::sin(a)};};
    auto bark=rgb(birch ? 0xb7b6af : pine ? 0x704e3c : 0x493f35);
    int sides=distant ? 4 : 8;
    for(int i=0;i<sides;++i) {
        float a=6.283185f*i/sides,b=6.283185f*(i+1)/sides;
        m.quad(radial(a,-.38f,.19f),radial(b,-.38f,.19f),radial(b,height,.02f),radial(a,height,.02f),bark,40);
    }
    if(birch) {
        for(int i=0;i<(distant ? 8 : 22);++i) {
            float a=i*2.4f,y=3.f+8.f*i/(distant ? 8 : 22);
            Vec start{0,y,0},tip=radial(a,y+1.6f,2.5f-.13f*y);
            m.beam(start,tip,.048f,0x584f49);
            if(!distant) m.beam((start+tip)*.5f,tip+radial(a+.95f,.82f,.8f),.025f,0x514940);
        }
    } else {
        int rings=distant ? 6 : pine ? 12 : 19;
        for(int i=0;i<rings;++i) {
            float t=float(i)/rings,y=height*(pine ? .52f+.46f*t : .12f+.86f*t);
            float r=(pine ? 2.8f : 2.5f)*(1-.86f*t);
            int count=distant ? 7 : 10;
            for(int k=0;k<count;++k) {
                float a=k*6.283185f/count+i*2.4f;
                auto edge=[&](float angle,float factor) {
                    return radial(angle,y+.31f*std::sin(angle*3+i),r*factor*(.92f+.14f*std::cos(angle*4-i)));
                };
                Vec tip=edge(a,1),l=edge(a-3.15f/count,.63f),b=edge(a+3.15f/count,.63f);
                Vec top{0,std::min(height,y+height/rings*1.75f),0};
                auto green=rgb(pine ? 0x364938 : 0x223b32)*(.84f+.29f*t);
                if(distant) {
                    m.tri(top,l,tip,green);
                    m.tri(top,tip,b,green);
                    continue;
                }
                Vec spine=top*.38f+tip*.62f+Vec{0,.23f,0};
                Vec lateral=radial(a+1.571f,0,r*.18f);
                m.tri(top,spine+lateral,tip,green);
                m.tri(top,tip,spine-lateral,green);
                for(float side:{-1.f,1.f}) {
                    for(int j=1;j<=3;++j) {
                        float u=j*.22f;
                        Vec root=top*(1-u)+tip*u;
                        Vec end=root+(tip-top)*.23f+lateral*(side*(2.1f-u))+Vec{0,-.22f,0};
                        Vec fork=root+(tip-top)*.29f;
                        m.tri(root,end,fork,green*(.83f+j*.08f));
                        if((k+i+j)%3==0) {
                            Vec lift{0,.037f,0};
                            m.tri(root+lift,end*.8f+root*.2f+lift,fork+lift,rgb(0xc6d3df),41);
                        }
                    }
                }
            }
        }
    }
    for(auto& v:m.mesh) if(!v.material) v.material=40;
    return std::move(m.mesh);
}
}
