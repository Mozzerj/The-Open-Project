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
    // Exercise both hinge directions, including a blank mesh for a fixed
    // surface. Verify the art follows measured inputs when the body is still.
    auto wing=std::make_shared<FixedWing>();
    wing->legs={{-2.34f,-.61f,-1.4f,"door_left",{-.47f,-.63f,-.91f}},
                {-2.34f,.61f,1.4f,"door_right",{.47f,-.63f,-.91f}},
                {2.37f,0,1.69f,"door_nose",{0,-.94f,2.32f}}};
    wing->surfaces.resize(4);
    wing->surfaces[0].mesh="stabilator_left"; wing->surfaces[0].pitch=-.2f;
    wing->surfaces[1].mesh="flaperon_right"; wing->surfaces[1].roll=.3f;
    wing->surfaces[2].mesh="rudder"; wing->surfaces[2].vertical=true; wing->surfaces[2].yaw=.24f;
    config->wing=wing;
    UtilityModel plane(car.type,visual,config.get());
    VehicleVisual cache;
    auto& moving=plane.model->hinges;
    auto f=car.body.pose;
    for(int tick=0;tick<=100;++tick) {
        float t=tick*.01f;
        car.flight.retraction=t;
        if(!cache.update(car,false,true) || cache.update(car,false,true))
            throw std::runtime_error("Gear motion failed cache invalidation");
        draws.clear();
        out.clear();
        plane.append(out,car,false,&draws);
        if(draws.size()!=(tick==100?7:13)) throw std::runtime_error("Incorrect stowed geometry");
        for(int i=0;i<3;++i) {
            auto door=draws[1+i*(tick==100?1:3)].pose;
            close(door.o,f.point(moving[i].pivot));
            if(t<=gearClearance) close(door.y,f.y);
            if(tick==100) { close(door.y,f.tilt(wing->legs[i].door).y); continue; }
            auto arm=draws[2+i*3].pose;
            auto wheel=draws[3+i*3].pose;
            close(arm.o,f.point(legs[i].mount));
            close(arm.point(legs[i].hub-legs[i].mount),wheel.o);
            if(wheel!=car.impactFrame(i+3)) throw std::runtime_error("Wheel art and impact poses disagree");
            if(!tick && wheel!=car.wheels[i].pose) throw std::runtime_error("Wheel popped on extension");
            if(t>=gearClearance && wheel.o.y<arm.o.y) throw std::runtime_error("Gear closed below bay");
        }
    }
    car.flight.elevator=.6f;
    car.flight.aileron=-.8f;
    car.flight.rudder=.5f;
    if(!cache.update(car,false,true)) throw std::runtime_error("Surface motion stayed cached");
    draws.clear();
    plane.append(out,car,false,&draws);
    for(int i=0;i<3;++i) close(draws[i+4].pose.o,f.point(moving[3+i].pivot));
    close(draws[4].pose.z,f.pitch(.12f).z);
    close(draws[5].pose.z,f.pitch(.24f).z);
    close(draws[6].pose.z,f.turn(.12f).z);
    SessionAssets plain;
    plain.vehicle.clear();
    config->radii={.355f,.355f,.232f};
    config->shell={{{0,0,0},{1,1,2},0}};
    config->modules=int(config->shell.size());
    UtilityModel boxes(car.type,plain,config.get());
    for(float travel:{0.f,.5f,1.f}) {
        car.flight.retraction=travel;
        draws.clear();
        boxes.append(out,car,false,&draws);
        if(draws.size()!=(travel==1?1:4) || draws[0].mesh->size()!=36)
            throw std::runtime_error("Model-free aircraft geometry");
        for(size_t j=1;j<draws.size();++j) {
            close(draws[j].pose.o,car.wheelFrame(int(j-1)).o);
            if(std::abs(infantry::length(draws[j].pose.x)-config->radii[j-1])>.00001f)
                throw std::runtime_error("Model-free tyre size");
        }
    }
    visual.wheels[0]=visual.wheels[1];
    try { UtilityModel invalid(car.type,visual,config.get()); }
    catch(const std::runtime_error&) {
        std::cout<<"PASS rest geometry, struts, steering, spin, folding gear, doors, controls and duplicate binding rejection\n";
        return 0;
    }
    throw std::runtime_error("Duplicate wheel binding accepted");
}
