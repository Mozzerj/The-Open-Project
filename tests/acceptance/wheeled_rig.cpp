// Compile the public aircraft study and ensure the rigid renderer preserves
// its neutral shape, then drive the leg transforms directly with contact poses.
// No flight or ground solver is required for this model-space check.
#include "../../src/range/scene.hpp"
#include "../../src/range/vehicle_view.hpp"
#include <iostream>

using namespace top::range;
int main() {
    top::model::Recipe recipe{};
    recipe.files[0]="assets/studies/f16/models/airframe/f16.gltf";
    auto compiled=top::model::compile(recipe,"build/wheel-test");
    SessionAssets visual;
    visual.vehicle=compiled.path.string();
    visual.wheeledRig=true;
    visual.wheels={"wheel_left","wheel_right","wheel_nose"};
    auto config=std::make_shared<VehicleSpec>();
    config->count=3;
    config->mounts.resize(3);
    Truck car(VehicleType::direct,{31,1.92f,23},config,.32f);
    UtilityModel rig(car.type,visual,config.get());
    auto& legs=rig.model->suspension;
    for(int i=0;i<3;++i) car.wheels[i].pose=car.body.pose.at(legs.at(i).hub);

    std::vector<RigidDraw> draws;
    std::vector<infantry::BodyVertex> out;
    rig.append(out,car,false,&draws);
    if(!out.empty() || draws.size()!=7) throw std::runtime_error("Expected hull and three strut/wheel pairs");
    auto close=[](Vec a,Vec b) {
        if(infantry::length(a-b)>.00002f) throw std::runtime_error("Wrong rigid attachment");
    };
    // Each source primitive must appear exactly once in its original pose.
    size_t next[7]{};
    for(auto& part:compiled.asset->levels[0]) {
        auto& node=compiled.asset->nodes[part.node];
        int index=0;
        for(int i=0;i<3;++i) {
            if(node.name==visual.wheels[i]) index=2*i+2;
            if(node.name=="strut"+visual.wheels[i].substr(5)) index=2*i+1;
        }
        auto& d=draws[index];
        for(auto j:part.indices) {
            auto p=top::model::point(node.world,part.vertices[j].position);
            close(car.body.pose.point(p),d.pose.point(d.mesh->at(next[index]++).pos));
        }
    }
    for(int i=0;i<7;++i) if(next[i]!=draws[i].mesh->size()) throw std::runtime_error("Duplicated geometry");

    car.body.pose=car.body.pose.pitch(.06f);
    for(int i=0;i<3;++i) {
        auto offset=legs[i].hub+Vec{0,i==2?.12f:-.04f,0};
        car.wheels[i].pose=car.body.pose.at(offset).turn(i==2?.3f:0).pitch(1.1f);
    }
    draws.clear();
    rig.append(out,car,false,&draws);
    for(int i=0;i<3;++i) {
        auto& strut=draws[2*i+1].pose;
        auto& wheel=draws[2*i+2].pose;
        close(strut.o,car.body.pose.point(legs[i].mount));
        close(strut.point(legs[i].hub-legs[i].mount),wheel.o);
        if(wheel!=car.wheels[i].pose) throw std::runtime_error("Wheel lost steering or spin");
    }
    rig.append(out,car);
    size_t vertex=0;
    for(auto& d:draws) for(auto& v:*d.mesh) close(out.at(vertex++).pos,d.pose.point(v.pos));
    if(vertex!=out.size()) throw std::runtime_error("Immediate and cached draws differ");
    visual.wheels[0]=visual.wheels[1];
    try { UtilityModel invalid(car.type,visual,config.get()); }
    catch(const std::runtime_error&) {
        std::cout<<"PASS rest geometry, struts, steering, spin and duplicate binding rejection\n";
        return 0;
    }
    throw std::runtime_error("Duplicate wheel binding accepted");
}
