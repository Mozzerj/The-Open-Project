// Presentation and Creator previews use the same bounded, metre-scale terrain.
// The stock terrain atlas supplies snow, dirt and wetness. No collision world,
// player, survey pages or gameplay random stream is needed to build the mesh.
#pragma once
#include "../../range/forest.hpp"
#include <stop_token>

namespace top::range::backdrop {
struct Track {
    float width,bend,rut,snow,relief;
    int distance;
    unsigned seed;
    float centre(float z) const {
        float d=std::max(0.f,-z);
        return bend*(.61f-.61f*std::cos(std::min(3.14159f,d*.199f)))+.12f*z-
               std::max(0.f,d-16)*.73f;
    }
    float random() {
        seed=1664525u*seed+1013904223u;
        return (seed>>8)*(1.f/16777216);
    }
    float edge(float x,float z) const { return std::abs(x-centre(z)); }
    static float bump(float a) { return std::max(0.f,1-a*a); }
    // Use the same height query for wheel contact, roots, tufts and road vertices.
    Vec sample(float x,float z,Vec* layers=nullptr) const {
        float d=edge(x,z),bank=saturate((d-width+.3f)*.6f);
        float ripple=.5f*std::sin(x*6+std::cos(z*3))+.32f*std::sin(z*9-x*3)+.18f*std::sin(z*17+x*13);
        float tyre=d-width*.51f-.06f*std::sin(z*1.3f)-.04f*ripple;
        float groove=bump(tyre*3.2f);
        float wet=groove*(.65f+.25f*std::sin(z*1.8f+x)+.4f*ripple);
        float dust=saturate(.05f+bank+.45f*ripple+.3f*std::sin(x*2+z*.52f)+.54f*bump(d*2)-groove);
        if(layers) *layers={snow*dust,saturate(wet),bank};
        float slope=std::sin(z*.24f)*.082f+.018f*(-z);
        // Descending valley on the open side of the bend, with a distant ridge.
        float valley=saturate((x-7)*.06f)*saturate((-z-18)*.043f);
        slope+=valley*(-7.f+17.f*saturate((-z-52)*.028f));
        float ridge=std::sin(x*.49f+z*.13f)+.54f*std::cos(z*.69f-x*.37f)+.28f*std::sin(1.74f*x+z);
        float bankHeight=bank*(1.f-.84f*saturate((x-6)*.18f))*(.22f+relief*(.58f*ridge+.41f)*std::min(x>4?1.65f:4.f,d*.3f));
        float tread=.014f*groove*std::sin(31*z+13*std::abs(tyre));
        float mud=(.026f*ripple+tread)*(.35f+.65f*saturate((z+14)*.1f))+rut*(.43f*bump((std::abs(tyre)-.4f)*5.f)-groove);
        return {x,slope+bankHeight+.055f*snow*dust+std::max(-rut*.85f,mud),z};
    }
    void build(Mesh& mesh,std::vector<Tree>& trees,std::stop_token cancel,std::vector<std::array<Vec,3>>* collision=nullptr) {
        // Grade sample spacing outward, keeping consecutive rows stitched.
        std::vector<float> axis{0};
        for(float v=0;v<distance;) {
            v+=v<6 ? .09375f : v<18 ? .134f : v<22 ? .25f : v<44 ? 1.f : 2.5f;
            axis.push_back(v);
        }
        std::vector<Vertex> prev,row;
        size_t count=axis.size()*2-1;
        mesh.reserve(6*count*(axis.size()+12)+155000);
        prev.reserve(count); row.reserve(count);
        for(int j=collision?-30:-10;j<int(axis.size());++j) {
            if(cancel.stop_requested()) return;
            float z=j<0 ? -j*.6f : -axis[j];
            row.clear();
            for(int i=1-int(axis.size());i<int(axis.size());++i) {
                float x=i<0 ? -axis[-i] : axis[i];
                Vec mix{};
                Vec p=sample(x,z,&mix);
                row.push_back({p,mix,13.5f});
                size_t k=row.size()-1;
                if(!k || prev.empty()) continue;
                if(j>-10) mesh.insert(mesh.end(),{prev[k-1],prev[k],row[k],prev[k-1],row[k],row[k-1]});
                // Keep the run-up behind the camera off the GPU. Retain only
                // the road and shoulders for wheel and chassis contacts.
                if(collision && edge(x,z)<width+2.56f) {
                    collision->push_back({prev[k-1].pos,prev[k].pos,row[k].pos});
                    collision->push_back({prev[k-1].pos,row[k].pos,row[k-1].pos});
                }
            }
            prev.swap(row);
        }
        for(int i=0;i<distance*distance/6;++i) {
            float x=(random()-.5f)*distance*1.88f,z=3-random()*distance;
            if(edge(x,z)<width+1.3f || (x>0 && x<30 && z>-43) || (x>0 && random()<.6f)) continue;
            float height=.48f+.76f*random();
            if(x>0) height*=z<-64 ? .46f : .28f;
            trees.push_back({sample(x,z),height,random()*6.28f,random()<.89f?0:1});
        }
        // A mix of established trees and saplings masks the uniform trunk line.
        for(int i=0;i<110;++i) {
            float z=-random()*34,x=centre(z)-(width+.5f+random()*6);
            if(x>4 || z>-3) continue;
            trees.push_back({sample(x,z),.055f+.20f*random(),random()*6.28f,0});
        }
        for(int i=0;i<4300;++i) {
            float z=-random()*23,x=centre(z)+(random()-.5f)*18;
            float d=edge(x,z);
            if(d<width*.76f && (d>.36f || random()<.9f)) continue;
            auto p=sample(x,z);
            if(i%4==0) {
                // Broken granite, partly buried. Scale follows verge distance.
                float r=(d>width?(i%32==0?.52f:.16f):.044f)*(.25f+random());
                if(r<.12f) {
                    mesh.insert(mesh.end(),{{p,{.24f,.22f,.21f},0},{p+Vec{0,r*.55f,r},{.27f,.25f,.24f},0},
                                           {p+Vec{r,0,0},{.24f,.22f,.21f},0}});
                } else {
                    auto ring=[&](int j,float fraction,float y) {
                        float angle=(j%8)*infantry::pi*.25f;
                        float extent=r*fraction*(1+.12f*std::cos(3*angle+i));
                        return p+Vec{std::cos(angle)*extent,y*r+.06f*extent*std::sin(3*angle),std::sin(angle)*extent*.78f};
                    };
                    for(int j=0;j<8;++j) {
                        auto a=ring(j,1,-.6f),b=ring(j+1,1,-.6f);
                        auto c=ring(j,.85f,.24f),e=ring(j+1,.85f,.24f);
                        auto f=ring(j,.5f,.47f),g=ring(j+1,.5f,.47f);
                        Vec v{.31f,.29f,.26f},cap{.72f*snow,0,0};
                        Vec top=p+Vec{.1f*r,r*.52f,0};
                        mesh.insert(mesh.end(),{{a,v,0},{c,v,0},{b,v,0},{b,v,0},{c,v,0},{e,v,0},
                            {c,{},38},{f,cap,38},{e,{},38},{e,{},38},{f,cap,38},{g,cap,38},
                            {f,cap,38},{top,cap,38},{g,cap,38}});
                    }
                }
            }
            float h=.042f+.22f*random();
            for(int blade=0;blade<5;++blade) {
                Vec a=p+Vec{random()*.19f,-.034f,random()*.19f};
                Vec b=a+Vec{.024f,0,.025f*(random()-.5f)};
                Vec c=a+Vec{.21f*(random()-.4f),h*(.65f+random()*.5f),.12f*(random()-.5f)};
                Vec tint=Vec{.39f,.32f,.23f}*(random()+.5f);
                mesh.insert(mesh.end(),{{a,tint,0},{b,tint,0},{c,tint,0}});
            }
        }
    }
};
}
