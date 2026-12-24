#pragma once
#include "frame.hpp"
#include "forest.hpp"
#include "card.hpp"
#include "inventory_sheet.hpp"
#include "smoke.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace top::range {
using Byte = unsigned char;

// Shared mesh, terrain atlas and sun projection for both renderers.
struct SurfaceData {
    struct Group {
        int first{},count{};
        std::vector<ParticleSprite> placements;
    };
    Forest forest;
    std::array<Group,6> groups;
    Mesh prototypes(Forest source) {
        forest=std::move(source);
        Mesh all;
        for(int i=0;i<6;++i) {
            auto part=treeModel(i%3,i>=3);
            groups[i].first=int(all.size());
            groups[i].count=int(part.size());
            all.insert(all.end(),part.begin(),part.end());
        }
        return all;
    }
    void place(Vec eye) {
        for(auto& g:groups) g.placements.clear();
        for(auto& t:*forest) {
            Vec d=t.root-eye;
            float r=length2(d.x,d.z);
            if(r>195*195) continue;
            auto& g=groups[t.species+(r>52*52 ? 3 : 0)];
            g.placements.push_back({t.root,{t.scale,std::cos(t.angle),std::sin(t.angle)},{},{},{}});
        }
    }
    struct LitVertex { infantry::BodyVertex source; Vec normal; };
    std::vector<LitVertex> staging;
    template<class V>
    void prepare(std::span<const V> mesh) {
        if(mesh.size()%3) throw std::runtime_error("Incomplete surface triangle");
        staging.resize(mesh.size());
        for(std::size_t i=0;i<mesh.size();i+=3) {
            Vec a=mesh[i].pos;
            Vec n=infantry::cross(mesh[i+1].pos-a,mesh[i+2].pos-a);
            float squared=infantry::dot(n,n);
            n=squared>0 ? n*(1.f/std::sqrt(squared)) : Vec{0,1,0};
            for(auto j=i;j<i+3;++j) {
                auto& v=mesh[j];
                if constexpr(std::is_same_v<V,Vertex>)
                    staging[j]={{v.pos,v.colour,v.material,{}},n};
                else staging[j]={v,n};
            }
        }
    }
    static constexpr int resolution=1536;
    using Regions=std::array<std::array<float,4>,2>;
    static Regions regions(Vec at,Vec sun) {
        Vec sx=infantry::unit(infantry::cross({0,1,0},sun)),sy=infantry::cross(sun,sx);
        // Fixed extents and depth origin. Camera motion shifts each map by
        // integral light-space texels only, independent of yaw and FOV.
        Regions maps{};
        for(int i=0;i<2;++i) {
            float radius=i ? 160.f : 24.f, step=2*radius/resolution;
            auto snap=[&](Vec axis){return step*std::round(infantry::dot(at,axis)/step);};
            maps[i]={snap(sx),snap(sy),radius,0};
        }
        return maps;
    }
    static std::vector<Byte> terrainPixels() {
        std::ifstream file("assets/terrain.rgb",std::ios::binary);
        if(!file) file.open("../assets/terrain.rgb",std::ios::binary);
        std::vector<Byte> bytes(128*128*3*8);
        if(!file.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
            throw std::runtime_error("Missing or incomplete assets/terrain.rgb");
        // A 128-texel paint mask across a five-metre repeat. Both edges
        // meet on the line centre. Pad the row to fit the shared atlas.
        std::array<Byte,128*3> stripe{};
        constexpr Byte edge[]={255,112,24};
        for(int x=0;x<3;++x) for(int channel=0;channel<3;++channel)
            stripe[x*3+channel]=stripe[(127-x)*3+channel]=edge[x];
        bytes.reserve(9*stripe.size()*128);
        for(int y=0;y<128;++y) bytes.insert(bytes.end(),stripe.begin(),stripe.end());
        return bytes;
    }
};
} // namespace top::range
