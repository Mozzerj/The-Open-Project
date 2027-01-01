// range_gl.cpp exercises both graphics backends using the same public glTF
// compiler and hinge path as a vehicle package. No shipping art is changed.
#pragma once
#include "../../src/range/vehicle_view.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace top::range {
template<class Resolver>
void rigidPanelProbe(Resolver backend) {
    namespace fs=std::filesystem;
    auto root=fs::temp_directory_path()/("top-panel-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(root);
    struct Cleanup { fs::path path; ~Cleanup() { fs::remove_all(path); } } cleanup{root};
    model::Recipe recipe{};
    recipe.files[0]=root/"study.gltf";
    // One indexed square, UV0 and the red, green, blue, white PNG used by
    // material_probe.hpp. Plain hull sections surround the painted centre.
    std::ofstream(recipe.files[0])<<R"({
      "asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1,2,3,4]}],
      "nodes":[
        {"name":"body","mesh":0,"translation":[-3,0,0]},
        {"name":"paint","mesh":1,"translation":[1,0,0]},
        {"name":"trim","mesh":0,"translation":[3,0,0]},
        {"name":"panel","mesh":1,"translation":[-1,0,0]},
        {"name":"leg","mesh":0,"translation":[0,-3,0],"children":[5]},
        {"name":"wheel","mesh":0,"translation":[0,-1,0]}
      ],
      "meshes":[
        {"primitives":[{"attributes":{"POSITION":0},"indices":2,"material":0}]},
        {"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2,"material":1}]}
      ],
      "materials":[
        {"name":"plain","pbrMetallicRoughness":{"baseColorFactor":[0.25,0.025,0.5,1]}},
        {"name":"paint","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}
      ],
      "textures":[{"source":0}],
      "images":[{"bufferView":3,"mimeType":"image/png"}],
      "accessors":[
        {"bufferView":0,"componentType":5126,"count":4,"type":"VEC3","min":[-0.5,-0.5,0],"max":[0.5,0.5,0]},
        {"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"},
        {"bufferView":2,"componentType":5123,"count":6,"type":"SCALAR"}
      ],
      "bufferViews":[
        {"buffer":0,"byteLength":48},
        {"buffer":0,"byteOffset":48,"byteLength":32},
        {"buffer":0,"byteOffset":80,"byteLength":12},
        {"buffer":0,"byteOffset":92,"byteLength":75}
      ],
      "buffers":[{"byteLength":167,"uri":"data:application/octet-stream;base64,AAAAvwAAAL8AAAAAAAAAPwAAAL8AAAAAAAAAvwAAAD8AAAAAAAAAPwAAAD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AACAPwAAgD8AAAEAAgACAAEAAwCJUE5HDQoaCgAAAA1JSERSAAAAAgAAAAIIAgAAAP3UmnMAAAASSURBVHicY/jPwMAAwgz/gQAAH+4F+wvZaIsAAAAASUVORK5CYII="}]
    })";
    auto compiled=model::compile(recipe,root);
    auto files=std::make_shared<SessionAssets>();
    files->vehicle=compiled.path.string();
    files->vehicleAsset=compiled.asset;
    files->wheeledRig=true;
    files->wheels={"wheel"};
    auto pin=std::make_shared<Bindings>();
    pin->assets=files;
    BindingScope scope(pin);
    auto spec=std::make_shared<VehicleSpec>();
    spec->count=1;
    spec->mounts.resize(1);
    spec->damage.zones.resize(5);
    spec->damage.zones[4].centre={-.85f,0,0};
    auto wing=std::make_shared<FixedWing>();
    wing->legs.resize(1);
    auto& panel=wing->surfaces.emplace_back();
    panel.mesh="panel"; panel.section=4; panel.vertical=true; panel.yaw=.4f;
    spec->wing=wing;
    constexpr int width=256,height=128;
    Player eye;
    eye.pitch=0;
    Truck car(VehicleType::direct,eye.camera()-Vec{0,0,1/.62f},spec);
    car.flight.retraction=1;
    UtilityModel rig(car.type,*files,spec.get());
    Renderer renderer(backend,Mesh{});
    Score score;
    EffectFrame effects;
    for(unsigned tick=1;tick<=4;++tick) {
        auto expected=car.body.pose.at({-1,0,0});
        if(tick==2) {
            car.flight.rudder=1;
            expected=expected.turn(.4f);
        }
        if(tick==3) {
            car.sections[0].dent=.04f;
            car.sections[0].mark={.5f,.5f,0};
            car.sections[4].detached=0;
            car.loose.push_back({4,car.body,1});
            car.loose[0].body.pose=car.body.pose.at({-.45f,.25f,0}).tilt(.27f);
        }
        if(tick>=3) {
            if(tick==4) car.loose[0].body.pose=car.body.pose.at({-.9f,-.3f,0}).tilt(-.43f);
            expected=car.loose[0].body.pose.at({-.15f,0,0});
        }
        std::vector<infantry::BodyVertex> actors;
        std::vector<ActorSurface> paint;
        std::vector<RigidDraw> parts;
#ifdef TOP_VULKAN
        rig.append(actors,car,false,&parts,&paint);
        if(parts.size()!=(tick<3 ? 2u : 1u) || !parts.back().surface ||
           parts.back().surface->asset!=files->vehicleAsset.get() || paint.size()!=size_t(tick>=3))
            throw std::runtime_error("Unexpected panel binding");
#else
        rig.append(actors,car,false,nullptr,&paint);
        if(paint.size()!=2 || paint[0].first!=6 || paint[1].first!=18)
            throw std::runtime_error("Unexpected painted actor spans");
#endif
        RenderFrame frame{eye,{},score,false,false,0,-1,actors,{},tick,0,effects};
        frame.rigid=parts;
        frame.rigidRevision=tick;
        frame.actorSurfaces=paint;
        renderer.draw(frame,width,height);
        auto image=renderer.capture(width,height);
#ifdef TOP_VULKAN
        if(tick==1) {
            // A mod fleet can exceed the original 320 descriptor slots.
            // Alternate meshes so instancing cannot fold adjacent runs.
            auto fleet=parts;
            for(int i=0;i<165;++i) for(auto copy:parts) {
                copy.pose.o.x+=100.f+i;
                fleet.push_back(copy);
            }
            frame.rigid=fleet;
            for(int i=0;i<2;++i) {
                auto allocations=workStats.allocations;
                renderer.draw(frame,width,height);
                if(i && workStats.allocations!=allocations)
                    throw std::runtime_error("Repeated fleet draw allocated GPU buffers");
                if(renderer.capture(width,height)!=image)
                    throw std::runtime_error("Vehicle descriptor reuse changed the visible panel");
            }
        }
#endif
        for(bool hull:{false,true}) for(int j=0;j<4;++j) {
            auto pose=hull ? car.body.pose.at({1,0,0}) : expected;
            float u=(j%2)*.5f+.25f,v=(j/2)*.5f+.25f;
            Vec local{u-.5f,v-.5f,0};
            // The top left hull corner moves 4 cm. Project the same texel
            // in each triangle using that corner's barycentric weight.
            if(hull && tick>=3) local=local-infantry::unit(Vec{1,1,0})*(.04f*std::min(1-u,v));
            auto p=pose.point(local)-eye.camera();
            int x=int(128-64*p.x/(.62f*p.z)),y=int(64-64*p.y/(.62f*p.z));
            for(int k=0;k<3;++k) {
                auto value=image.at(4*(x+width*y)+k);
                if((j==3 || k==j) ? value<=100 : value>=75)
                    throw std::runtime_error(std::string(hull ? "Hull" : "Panel")+" texture at step "+std::to_string(tick)+
                                             " quadrant "+std::to_string(j)+" channel "+std::to_string(k)+
                                             " value "+std::to_string(value));
            }
        }
    }
    std::cout<<"PASS textured rigid panel through hinge, dent and detachment\n";
}
}
