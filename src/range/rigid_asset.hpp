// carrier_model.hpp and gear_models.hpp consume named rigid meshes. Decode
// legacy TOP1 or use model.hpp for compiled glTF and its optional wheel pivots.
#pragma once
#include "shapes.hpp"
#include "../content/model.hpp"
#include <fstream>
#include <map>
#include <span>
#include <string_view>
#include <stdexcept>

namespace top::range {
// Blender glTF is packed offline. No parser or modelling dependency in the client.
struct RigidAsset {
    std::map<std::string,Mesh> parts;
    // A wheeled rig is authored in a single rest pose. Resolve names and
    // subtract the bind pivots once, keeping local +X as the wheel axle.
    struct Suspension {
        Vec hub{},mount{};
        float inverseDrop{};
        Mesh wheel,strut;
    };
    std::vector<Suspension> suspension;
    struct Hinge { Vec pivot{}; Mesh mesh; };
    std::vector<Hinge> hinges;
    explicit RigidAsset(const std::string& path,std::span<const std::string> wheels={},
                        std::span<const std::string_view> articulated={}) {
        if(path.ends_with(".top2")) {
            auto a=model::load(path);
            struct Binding { Mesh* mesh{}; Vec pivot{}; };
            std::vector<Binding> bindings;
            if(!wheels.empty()) {
                auto& hull=parts["body"];
                bindings.resize(a.nodes.size(),Binding{&hull,{}});
                suspension.resize(wheels.size());
                auto bind=[&](model::Key key,Mesh& mesh) {
                    auto& node=a.nodes.at(key);
                    auto& target=bindings.at(key);
                    if(target.mesh!=&hull || node.name=="body")
                        throw std::runtime_error("Overlapping rigid mesh binding: "+node.name);
                    target={&mesh,model::point(node.world,{})};
                    return target.pivot;
                };
                auto find=[&](std::string_view name) {
                    auto it=std::find_if(a.nodes.begin(),a.nodes.end(),[&](auto& n){return n.name==name;});
                    if(it==a.nodes.end()) throw std::runtime_error("Missing rigid node: "+std::string(name));
                    return model::Key(it-a.nodes.begin());
                };
                hinges.resize(articulated.size());
                for(size_t i=0;i<articulated.size();++i) if(!articulated[i].empty())
                    hinges[i].pivot=bind(find(articulated[i]),hinges[i].mesh);
                for(size_t i=0;i<wheels.size();++i) {
                    auto& leg=suspension[i];
                    auto key=find(wheels[i]);
                    leg.hub=bind(key,leg.wheel);
                    auto parent=a.nodes[key].parent;
                    if(parent==model::none || a.nodes.at(parent).name=="body") {
                        if(!articulated.empty()) throw std::runtime_error("Retractable wheel needs a strut parent: "+wheels[i]);
                        continue;
                    }
                    leg.mount=bind(parent,leg.strut);
                    float drop=leg.hub.y-leg.mount.y;
                    if(drop>=-.001f) throw std::runtime_error("Strut pivot must be above wheel: "+wheels[i]);
                    leg.inverseDrop=1.f/drop;
                }
            }
            for(auto& p:a.levels[0]) {
                auto& node=a.nodes[p.node];
                auto binding=bindings.empty()?Binding{&parts[node.name],{}}:bindings[p.node];
                auto& c=a.materials[p.material].colour;
                for(auto i:p.indices) binding.mesh->push_back({model::point(node.world,p.vertices[i].position)-binding.pivot,
                    {std::sqrt(c[0]),std::sqrt(c[1]),std::sqrt(c[2])},0});
            }
            for(size_t i=0;i<articulated.size();++i)
                if(!articulated[i].empty() && hinges[i].mesh.empty())
                    throw std::runtime_error("Empty rigid mesh: "+std::string(articulated[i]));
            for(size_t i=0;i<suspension.size();++i)
                if(suspension[i].wheel.empty()) throw std::runtime_error("Empty wheel mesh: "+wheels[i]);
            return;
        }
        if(!wheels.empty()) throw std::runtime_error("Wheeled model rig requires compiled glTF");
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
