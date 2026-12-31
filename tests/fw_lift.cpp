// Isolate the fixed-wing load calculation from Jolt, gear logic and AI.
// A symmetric test rig checks signs, wind, actuator travel and dissipation.
#include "../src/range/fixed_wing.hpp"
#include <iostream>

using namespace top::range;
namespace {
float flat(int,int){return 0;}
void check(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}
Vec stream(float speed,float incidence) {
    return {0,-speed*std::sin(incidence),speed*std::cos(incidence)};
}
}

int main() {
    World world(Terrain{flat,256});
    auto spec=std::make_shared<VehicleSpec>();
    auto wing=std::make_shared<FixedWing>();
    wing->rate=2.5f;
    wing->dragArea=.85f;
    wing->gearArea=1.2f;
    wing->surfaces={
        {{ 2.30f,.22f,-.65f},15,5,.055f,.30f,.10f,0,.055f,0,false,{}},
        {{-2.30f,.22f,-.65f},15,5,.055f,.30f,.10f,0,-.055f,0,false,{}},
        {{ 1.45f,.03f,-5.73f},3.5f,3.8f,-.01f,.38f,.12f,-.30f,0,0,false,{}},
        {{-1.45f,.03f,-5.73f},3.5f,3.8f,-.01f,.38f,.12f,-.30f,0,0,false,{}},
        {{0,1.52f,-5.35f},5,3,0,.35f,.12f,0,0,.24f,true,{}}
    };
    spec->wing=wing;
    spec->thrustN=60000;
    spec->dryKg=9700;
    spec->dryCentre={0,0,-.55f};
    spec->fuelLitres=300;
    Truck v(VehicleType::direct,{},spec);
    auto& f=v.flight;
    DriveInput full{.pedal=1,.elevator=1,.aileron=1};
    check(wingLoads(v,full,world).force==Vec{} && f.airspeed==0,"Still-air force at rest");
    check(std::abs(f.elevator-.025f)<1e-6f && f.elevator==f.aileron && f.aileron==f.rudder,"Actuator slew");
    v.body.velocity={0,0,100};
    auto sample=[&](DriveInput command){
        AirLoads loads;
        for(int i=0;i<90;++i)loads=wingLoads(v,command,world);
        return loads;
    };
    auto down=sample({});
    f.retraction=1;
    auto up=sample({});
    check(std::abs(up.force.z-down.force.z-.5f*1.225f*10000*wing->gearArea)<.1f,"Gear drag");
    check(up.force.z<0 && up.force.y>0 && std::abs(up.moment.z)<1,"Missing drag or asymmetric neutral lift");
    auto pull=sample({.elevator=1}),push=sample({.elevator=-1});
    auto right=sample({.aileron=1}),left=sample({.aileron=-1});
    auto yawRight=sample({.pedal=1}),yawLeft=sample({.pedal=-1});
    check(pull.moment.x<0 && push.moment.x>0,"Pitch direction");
    check(right.moment.z>0 && left.moment.z<0,"Roll direction");
    check(yawRight.moment.y<0 && yawLeft.moment.y>0,"Yaw direction");
    world.breeze=v.body.velocity;
    check(sample({}).force==Vec{} && f.airspeed==0,"Wind must be subtracted");
    world.breeze={};
    v.body.velocity=stream(120,.022f);
    auto level=sample({.elevator=.074f});
    check(std::abs(f.alpha-.022f)<1e-5f && std::abs(f.airspeed-120)<.001f,"Air data");
    check(std::abs(level.force.y-v.mass*9.81f)<4000,"Level flight outside expected lift range");

    // One panel with zero incidence isolates the lift law and signed angles.
    wing->surfaces={{{0,0,0},10,5,0,.30f,.10f,0,0,0,false,{}}};
    auto lift=[&](float a) {
        v.body.velocity=stream(100,a);
        auto result=sample({});
        return infantry::dot(result.force,Vec{0,std::cos(a),std::sin(a)});
    };
    float peak=lift(.30f);
    check(peak>lift(.14f) && peak>lift(.6f) && std::abs(lift(1.57f))<10,"Post-stall lift");
    check(std::abs(peak+lift(-.30f))<1,"Signed lift");
    auto response=std::make_shared<sim::Response>();
    for(int i=0;i<=sim::Response::intervals;++i)response->y[i]=.5f*i/sim::Response::intervals;
    auto responses=std::make_shared<sim::Set>();
    (*responses)[sim::lift]=response;
    spec->responses=responses;
    check(std::abs(lift(0))<.01f && std::abs(lift(.30f)-.5f*peak)<1,"Public lift curve");
    for(int i=-180;i<=180;++i) {
        v.body.velocity=stream(100,i*infantry::pi/180);
        v.body.spin={.4f,-.1f,.7f};
        auto loads=wingLoads(v,full,world);
        float power=infantry::dot(loads.force,v.body.velocity)+infantry::dot(loads.moment,v.body.spin);
        check(std::isfinite(power) && power<=0,"Aerodynamics added energy");
    }
    std::cout<<"lift_N="<<level.force.y<<" drag_N="<<-up.force.z<<" stall_N="<<peak
             <<" pitch_Nm="<<pull.moment.x<<" roll_Nm="<<right.moment.z<<" yaw_Nm="<<yawRight.moment.y<<'\n';
}
