#pragma once
#include "physical_objects.hpp"
#include <memory>

namespace top::range {
struct World;
struct DriveInput {
    float throttle{},steer{},brake{};
    bool ignition{},range{},lock{},pressure{},shift{},parking{},camera{};
    bool operator==(const DriveInput&) const = default;
};
struct RigidState {
    infantry::Frame pose;
    Vec velocity{},spin{};
    bool operator==(const RigidState&) const = default;
};
struct Module { Vec center,half; int part; };
struct UtilitySpec {
    float dryKg=1940,torque=470,radius=.415f,width=.285f,finalDrive=4.1f,reduction=2.3f;
    bool locking=true,inflation=true,speedAssist=true;
    std::array<Vec,4> mounts{{{.81f,-.08f,1.42f},{-.81f,-.08f,1.42f},{.81f,-.08f,-1.42f},{-.81f,-.08f,-1.42f}}};
    std::array<Vec,4> seats{{{.44f,.98f,.45f},{-.44f,.98f,.45f},{.44f,.98f,-.43f},{-.44f,.98f,-.43f}}};
    std::array<Module,8> shell{{
        {{0,0,0},{.96f,.23f,2.27f},0},{{0,.375f,1.585f},{.91f,.16f,.655f},1},
        {{0,.38f,-1.58f},{.84f,.145f,.63f},2},{{0,1.28f,.04f},{.93f,.06f,.93f},0},
        {{.92f,.42f,.04f},{.04f,.19f,.93f},0},{{-.92f,.42f,.04f},{.04f,.19f,.93f},0},
        {{0,.87f,-.87f},{.9f,.36f,.04f},0},{{0,.54f,.89f},{.89f,.12f,.07f},0}}};
};
inline constexpr UtilitySpec utility{};
struct WheelState {
    infantry::Frame pose;
    float travel{},slip{},sideSlip{};
    bool contact{};
    bool operator==(const WheelState&) const = default;
};
struct Road {
    float grip,resistance;
    static Road sample(Vec p,bool lowPressure) {
        if(std::abs(p.x)<3 && p.z>=46 && p.z<64) return lowPressure ? Road{.73f,.055f} : Road{.49f,.095f};
        if(std::abs(p.x)<3 && p.z>=64 && p.z<80) return {.62f,.015f};
        return {lowPressure ? .87f : 1.f,.008f};
    }
};
struct Truck {
    static constexpr int id=20001;
    RigidState body{{{1,.89f,23}}};
    std::array<WheelState,4> wheels{};
    std::array<int,4> occupants{};
    std::array<float,7> condition{1,1,1,1,1,1,1};
    double fuel=74;
    float mass=utility.dryKg+74*.83f,rpm{},steer{},shock{};
    Vec centre{};
    std::array<float,4> loads{};
    float freightKg{};
    int gear{},direction=1,cargo=-1;
    bool running{},low{},locked{},soft{},park=true,external{};
    Truck() {
        for(int i=0;i<4;++i) wheels[i].pose=body.pose.at(utility.mounts[i]-Vec{0,.395f,0});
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
        mass=utility.dryKg+fuelKg+freight;
        Vec moment={0,.55f*freight,-1.55f*freight-fuelKg};
        for(int i=0;i<4;++i) {
            mass+=riders[i];
            moment=moment+(utility.seats[i]-Vec{0,.46f,0})*riders[i];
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
        for(auto m:utility.shell) test(body.pose.at(m.center),m.half,m.part);
        for(int i=0;i<4;++i) test(wheels[i].pose,{utility.width*.5f,utility.radius,utility.radius},3+i);
        return best;
    }
    bool touches(Vec p,float height) const {
        auto& f=body.pose;
        for(float h=.2f;h<height+.2f;h+=.32f) {
            Vec d=p+Vec{0,std::min(h,height),0}-f.point({0,.31f,0});
            if(std::abs(infantry::dot(d,f.x))<1.29f && std::abs(infantry::dot(d,f.y))<1.25f &&
               std::abs(infantry::dot(d,f.z))<2.59f) return true;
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
