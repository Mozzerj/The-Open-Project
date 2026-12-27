// carrier_model.hpp and gear_models.hpp use this file to decode bounded indexed TOP1 meshes by part name.
// It uses shapes.hpp to emit consistently wound primitives for meshes and collision.
#pragma once
#include "shapes.hpp"
#include "../content/model.hpp"
#include <fstream>
#include <map>
#include <stdexcept>

namespace top::range {
// Blender glTF is packed offline. No parser or modelling dependency in the client.
struct RigidAsset {
    std::map<std::string,Mesh> parts;
    explicit RigidAsset(const std::string& path) {
        if(path.ends_with(".top2")) {
            auto a=model::load(path);
            for(auto& p:a.levels[0]) {
                auto& node=a.nodes[p.node];
                auto& mesh=parts[node.name];
                auto& c=a.materials[p.material].colour;
                for(auto i:p.indices) mesh.push_back({model::point(node.world,p.vertices[i].position),
                    {std::sqrt(c[0]),std::sqrt(c[1]),std::sqrt(c[2])},0});
            }
            return;
        }
        std::ifstream stream(path,std::ios::binary);
        if(!stream) stream.open("../"+path,std::ios::binary);
        auto fail=[&]{ throw std::runtime_error("Missing or invalid rigid model: "+path); };
        auto read=[&](auto& value) {
            if(!stream.read(reinterpret_cast<char*>(&value),sizeof(value))) fail();
        };
        uint32_t magic,count;
        read(magic); read(count);
        if(magic!=0x31504f54 || count>128) fail();
        int remaining=1500000;
        while(count--) {
            char name[16];
            uint32_t n,size;
            read(name); read(n); read(size);
            if(name[15] || !name[0] || parts.count(name) || n>65535 || size%3 || size>unsigned(remaining)) fail();
            remaining-=int(size);
            std::vector<Vertex> data(n);
            for(auto& v:data) {
                int16_t p[3];
                unsigned char c[4];
                read(p); read(c);
                v={{p[0]*.001f,p[1]*.001f,p[2]*.001f},rgb((c[0]<<16)|(c[1]<<8)|c[2]),float(c[3])};
            }
            auto& mesh=parts[name];
            mesh.reserve(size);
            for(uint32_t i=0;i<size;++i) {
                uint16_t index;
                read(index);
                if(index>=n) fail();
                mesh.push_back(data[index]);
            }
        }
    }
};
}
