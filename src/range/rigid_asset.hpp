// carrier_model.hpp and gear_models.hpp consume named rigid meshes. Decode
// legacy TOP1 or use model.hpp for compiled glTF and its optional wheel pivots.
#pragma once
#include "shapes.hpp"
#include "rigid_surface.hpp"
#include <fstream>
#include <map>
#include <span>
#include <string_view>
#include <stdexcept>

namespace top::range {
// Blender glTF is packed offline. No parser or modelling dependency in the client.
struct RigidAsset {
    struct Part {
        Mesh vertices;
        std::unique_ptr<RigidSurface> surface;
        model::Key firstMaterial{};
        size_t size() const { return vertices.size(); }
        bool empty() const { return vertices.empty(); }
        void append(const model::Asset& a,const model::Primitive& p,Vec pivot) {
            const auto& material=a.materials[p.material];
            const auto& c=material.colour;
            const auto& transform=a.nodes[p.node].world;
            const bool textured=material.images[0]!=model::none;
            const auto first=unsigned(size()),count=unsigned(p.indices.size());
            // A colour-only rig keeps a plain mesh and a single transform.
            // A mixed mesh may start with an arbitrarily long untextured run.
            if(!first) firstMaterial=p.material;
            if(textured && !surface) {
                surface=std::make_unique<RigidSurface>();
                surface->asset=&a;
                if(first) {
                    surface->spans.push_back({0,first,firstMaterial});
                    surface->pattern.resize(first);
                }
            }
            if(surface) {
                auto& spans=surface->spans;
                // The factor travels with each vertex. Adjacent materials
                // sharing an image and sampler can use one binding.
                auto sameBinding=[&](model::Key key) {
                    auto& previous=a.materials[key];
                    return previous.images[0]==material.images[0] && (!textured || previous.sampler==material.sampler);
                };
                if(!spans.empty() && sameBinding(spans.back().material)) spans.back().count+=count;
                else spans.push_back({first,count,p.material});
                for(auto i:p.indices) {
                    auto uv=p.vertices[i].uv;
                    surface->pattern.push_back(textured ? Vec{uv[0],uv[1],1} : Vec{});
                }
            }
            for(auto i:p.indices)
                vertices.push_back({model::point(transform,p.vertices[i].position)-pivot,{c[0],c[1],c[2]},5.25f});
        }
    };
    std::shared_ptr<const model::Asset> source;
    std::map<std::string,Part> parts;
    // A wheeled rig is authored in a single rest pose. Resolve names and
    // subtract the bind pivots once, keeping local +X as the wheel axle.
    struct Suspension {
        Vec hub{},mount{};
        float inverseDrop{};
        Part wheel,strut;
    };
    std::vector<Suspension> suspension;
    struct Hinge { Vec pivot{}; Part mesh; };
    std::vector<Hinge> hinges;
    explicit RigidAsset(const std::string& path,std::span<const std::string> wheels={},
                        std::span<const std::string_view> articulated={},
                        std::shared_ptr<const model::Asset> compiled={}) {
        if(path.ends_with(".top2")) {
            source=compiled ? std::move(compiled) : std::make_shared<model::Asset>(model::load(path));
            const auto& a=*source;
            struct Binding { Part* mesh{}; Vec pivot{}; };
            std::vector<Binding> bindings;
            if(!wheels.empty()) {
                auto& hull=parts["body"];
                bindings.resize(a.nodes.size(),Binding{&hull,{}});
                suspension.resize(wheels.size());
                auto bind=[&](model::Key key,Part& mesh) {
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
                binding.mesh->append(a,p,binding.pivot);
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
            auto& mesh=parts[name].vertices;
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
