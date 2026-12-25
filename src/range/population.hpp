// Meridia builds one deterministic catalogue for a public survey.
// Landmarks stores placements shared by collision and the streamed meshes.
// The terrain sampler supplies biome, roads and final elevations in map metres.
#pragma once
#include "island.hpp"
#include "landmarks.hpp"

namespace top::range::island {
inline unsigned scatter(unsigned a) {
    a^=a>>16; a*=0x7feb352dU; a^=a>>15; a*=0x846ca68bU;
    return a^(a>>16);
}
template<class Map> Landmarks populate(const Map& map) {
    Landmarks result;
    auto& plan=map.plan;
    if(!plan.populated) return result;
    auto seed=[&](int x,int z){return scatter(plan.seed^scatter(unsigned(x))^(unsigned(z)*2654435761U));};
    auto reserved=[&](int x,int z) {
        return std::max(std::abs(x-plan.origin.x),std::abs(z-plan.origin.z))<536 ||
            std::max(std::abs(x),std::abs(z))>=plan.half-24;
    };
    auto place=[&](int x,int z,float w,float h,float depth,Form form,unsigned colour) {
        float y=map.elevation(x,z)-map.roadLevel;
        Vec p{float(x-plan.origin.x),y,float(z-plan.origin.z)};
        float sink=std::max(w,depth)>.9f ? std::min(4.f,.18f*std::max(w,depth)) : .4f;
        result.add({{p-Vec{w*.5f,sink,depth*.5f},p+Vec{w*.5f,h,depth*.5f}},form,colour});
    };
    // Sample stand density before individual stems. Sparse regions can skip
    // most cells. Each cell has its own seed, independent of traversal order.
    for(int z=-plan.half;z<plan.half;z+=64) for(int x=-plan.half;x<plan.half;x+=64) {
        auto middle=survey(plan,float(x+32),float(z+32));
        if(middle.land.biome==Biome::ocean) continue;
        auto cover=plan.cover[int(middle.land.biome)];
        unsigned key=seed(x,z);
        float grove=.55f+.24f*std::sin(x*.012f+z*.007f)+.21f*std::cos(z*.017f-x*.004f);
        int count=int(cover.density*.16f*grove+float(key%100)/100);
        bool rock=key%9==0, farm=cover.field && key%43==0;
        for(int i=0;i<count+int(rock)+int(farm);++i) {
            unsigned n=scatter(key+unsigned(i));
            int a=x+int(n%30)*2+2,b=z+int((n>>6)%30)*2+2;
            if(reserved(a,b)) continue;
            auto g=survey(plan,float(a),float(b));
            if(g.submerged() || g.roadDistance<plan.roadWidth*.5f+10 || g.waterDistance<5 || g.strip) continue;
            bool town=false;
            for(auto& d:plan.districts)
                if(std::max(std::abs(a-d.centre.x),std::abs(b-d.centre.z))<d.radius+18) {town=true; break;}
            if(town) continue;
            float scale=.72f+.005f*((n>>16)%100);
            if(farm && i==0) {
                place(a,b,12,5,8,Form::house,0xb4a083);
                place(a,b+7,18,1.5f,1,Form::hedge,0x515f35);
            } else if(rock && i==count+int(farm)) place(a,b,2*scale,scale,1.6f*scale,Form::rock,0x75736b);
            else if(n%5==0 || !cover.crown) place(a,b,2,scale,2,Form::shrub,0x56663d);
            else place(a,b,.48f,scale*cover.height,.48f,cover.crown==1 ? Form::pine : Form::broad,
                       cover.crown==1 ? 0x304b3d : 0x475f31);
        }
    }
    // Lots sit between streets. Leave the runway, banks and through routes clear.
    for(auto& d:plan.districts) {
        int r=d.radius/d.spacing;
        for(int j=-r;j<r;++j) for(int i=-r;i<r;++i) {
            int x=d.centre.x+i*d.spacing+d.spacing/2,z=d.centre.z+j*d.spacing+d.spacing/2;
            if(reserved(x,z)) continue;
            unsigned n=seed(x,z);
            auto g=survey(plan,float(x),float(z));
            float width=std::min(36.f,d.spacing*.61f);
            if(g.submerged() || g.strip || g.waterDistance<width ||
               g.roadDistance<width*.72f+plan.roadWidth*.5f) continue;
            float h=3.f*(1+int(n%unsigned(d.floors)));
            if(d.style=="residential") {
                if(n%8) place(x,z,width*.82f,h,width*.63f,Form::house,
                              n&4 ? 0xb5a58d : 0x979c95);
            } else if(d.style=="airfield") {
                if(std::abs(z-d.centre.z)<50) continue;
                if(i==0 && j==1) place(x,z,9,23,9,Form::tower,0xb3b8b6);
                else if(std::abs(j+1)<=2) place(x,z,width,11,29,Form::hangar,0x82898a);
            } else if(d.style=="base") {
                if(std::abs(i)==r-1 && j==0) place(x,z,6,13,6,Form::tower,0x777454);
                else if(n%3) place(x,z,width,4,12,Form::barracks,0x676d53);
            } else if(d.style=="port" && n%3) {
                for(int k=-1;k<=1;++k) place(x,z+k*5,12,2.6f*(1+(n%3)),3,Form::container,
                                            k ? 0x7f4939 : 0x425669);
            } else place(x,z,width,6+h*.4f,width*.76f,Form::shed,0x8b8983);
        }
    }
    return result;
}
}
