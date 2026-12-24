#pragma once
#include "physical_objects.hpp"
#include "soil.hpp"
#include <memory>

namespace top::range {
struct World;
struct DriveInput {
    float throttle{},steer{},brake{};
    bool ignition{},range{},lock{},pressure{},shift{},parking{},camera{},handbrake{},reverse{};
    bool operator==(const DriveInput&) const = default;
};
struct RigidState {
    infantry::Frame pose;
    Vec velocity{},spin{};
    bool operator==(const RigidState&) const = default;
};
struct Module { Vec center,half; int part; };
enum class VehicleType { utility4x4,btr80 };
struct VehicleSpec {
    int count=4;
    float secondSteer=0,brake=3200,parking=4300,halfWidth=.97f,halfLength=2.27f;
    Vec lamp{.75f,.41f,2.3f};
    float dryKg=1940,torque=470,radius=.415f,width=.285f,finalDrive=4.1f,reduction=2.3f;
    bool locking=true,inflation=true,speedAssist=true;
    std::array<Vec,8> mounts{{{.81f,-.08f,1.42f},{-.81f,-.08f,1.42f},{.81f,-.08f,-1.42f},{-.81f,-.08f,-1.42f}}};
    std::array<Vec,4> seats{{{.44f,.98f,.45f},{-.44f,.98f,.45f},{.44f,.98f,-.43f},{-.44f,.98f,-.43f}}};
    std::array<Module,8> shell{{
        {{0,0,0},{.96f,.23f,2.27f},0},{{0,.375f,1.585f},{.91f,.16f,.655f},1},
        {{0,.38f,-1.58f},{.84f,.145f,.63f},2},{{0,1.28f,.04f},{.93f,.06f,.93f},0},
        {{.92f,.42f,.04f},{.04f,.19f,.93f},0},{{-.92f,.42f,.04f},{.04f,.19f,.93f},0},
        {{0,.87f,-.87f},{.9f,.36f,.04f},0},{{0,.54f,.89f},{.89f,.12f,.07f},0}}};
};
inline constexpr VehicleSpec utility{};
inline constexpr VehicleSpec carrier=[]{
    VehicleSpec s;
    s.count=8;
    s.secondSteer=.34f;
    s.halfWidth=1.45f;
    s.halfLength=3.825f;
    s.lamp={1.05f,.46f,3.58f};
    s.dryKg=13450;
    s.torque=1180;
    s.finalDrive=8.6f;
    s.brake=10200;
    s.parking=13000;
    s.radius=.558f;
    s.width=.355f;
    int i=0;
    for(float z:{2.4f,1.11f,-.69f,-1.98f})
        for(float x:{1.205f,-1.205f}) s.mounts[i++]={x,-.08f,z};
    s.seats={{{.48f,.96f,2.05f},{-.48f,.96f,2.05f},{.66f,.89f,-.64f},{-.66f,.89f,-.64f}}};
    s.shell={{{{0,.02f,0},{1,.26f,3.48f},0},{{0,.45f,-2.6f},{1.24f,.32f,.97f},1},
              {{0,.39f,3.12f},{1.09f,.20f,.62f},0},{{0,1.16f,.44f},{1.08f,.07f,2.18f},0},
              {{1.22f,.57f,0},{.15f,.38f,2.62f},0},{{-1.22f,.57f,0},{.15f,.38f,2.62f},0},
              {{0,1.49f,.59f},{.52f,.27f,.57f},0},{{0,.79f,-1.68f},{1,.29f,.12f},2}}};
    return s;
}();
struct WheelState {
    infantry::Frame pose;
    float travel{},slip{},sideSlip{};
    bool contact{};
    bool operator==(const WheelState&) const = default;
};
struct Truck {
    static constexpr int id=20001;
    RigidState body{{{1,.89f,23}}};
    VehicleType type=VehicleType::utility4x4;
    const VehicleSpec& spec() const { return type==VehicleType::btr80 ? carrier : utility; }
    std::array<WheelState,8> wheels{};
    std::array<int,4> occupants{};
    std::array<float,11> condition{1,1,1,1,1,1,1,1,1,1,1};
    double fuel=74;
    float mass=0,rpm{},steer{},shock{};
    Vec centre{};
    std::array<float,4> loads{};
    float freightKg{};
    int reversing{};
    int gear{},direction=1,cargo=-1;
    bool running{},low{},locked{},soft{},park=true,external{};
    Truck() : Truck(VehicleType::utility4x4,{1,.89f,23}) {}
    Truck(VehicleType model,Vec origin) : type(model) {
        body.pose.o=origin;
        weigh({},0);
        for(int i=0;i<spec().count;++i) wheels[i].pose=body.pose.at(spec().mounts[i]-Vec{0,.395f,0});
    }
    bool operator==(const Truck&) const = default;
    int seat(int host) const {
        for(int i=0;i<4;++i) if(occupants[i]==host) return i;
        return -1;
    }
    float speed() const { return infantry::length(body.velocity); }
    void weigh(std::array<float,4> riders,float freight) {
        loads=riders;
        freightKg=freight;
        float fuelKg=float(fuel)*.83f;
        mass=spec().dryKg+fuelKg+freight;
        Vec moment={0,.55f*freight,-1.55f*freight-fuelKg};
        for(int i=0;i<4;++i) {
            mass+=riders[i];
            moment=moment+(spec().seats[i]-Vec{0,.46f,0})*riders[i];
        }
        centre=moment*(1/mass);
    }
    float trace(Vec eye,Vec dir,float limit,float minimum,int& part) const {
        float best=-1;
        auto test=[&](infantry::Frame f,Vec h,int index) {
            auto axes=[&](Vec v){return Vec{infantry::dot(v,f.x),infantry::dot(v,f.y),infantry::dot(v,f.z)};};
            float d=boxEntry({h*(-1),h},axes(eye-f.o),axes(dir),limit,minimum);
            if(d>=0 && (best<0 || d<best)) { best=d; part=index; }
        };
        for(auto m:spec().shell) test(body.pose.at(m.center),m.half,m.part);
        for(int i=0;i<spec().count;++i) test(wheels[i].pose,{spec().width*.5f,spec().radius,spec().radius},3+i);
        return best;
    }
    bool touches(Vec p,float height) const {
        auto& f=body.pose;
        for(float h=.2f;h<height+.2f;h+=.32f) {
            Vec d=p+Vec{0,std::min(h,height),0}-f.point({0,.31f,0});
            if(std::abs(infantry::dot(d,f.x))<spec().halfWidth+.32f && std::abs(infantry::dot(d,f.y))<1.25f &&
               std::abs(infantry::dot(d,f.z))<spec().halfLength+.32f) return true;
        }
        return false;
    }
};
struct RigidWorld;
class VehiclePhysics {
    std::unique_ptr<RigidWorld> runtime;
public:
    VehiclePhysics();
    ~VehiclePhysics();
    VehiclePhysics(VehiclePhysics&&) noexcept;
    VehiclePhysics& operator=(VehiclePhysics&&) noexcept;
    Truck truck;
    bool enabled{};
    bool operator==(const VehiclePhysics& b) const { return enabled==b.enabled && truck==b.truck; }
    void step(const World&,DriveInput,std::span<const Box> people);
};
}
