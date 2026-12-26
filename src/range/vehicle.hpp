// VehiclePhysics and crew actions share chassis settings, occupant state and component condition.
// Soil supplies contact properties. Physical objects provide obstacles and cargo.
#pragma once
#include "bindings.hpp"
#include "../game/characters/control.hpp"
#include "../engine/core/memory.hpp"
#include "physical_objects.hpp"
#include "soil.hpp"
#include "profile.hpp"
#include <memory>

namespace top::content {struct Assembly;}
namespace top::range {
inline thread_local double vehicleStepMs{};
struct World;
struct DriveInput {
    float throttle{},steer{},brake{};
    bool ignition{},range{},lock{},pressure{},shift{},parking{},camera{},handbrake{},reverse{};
    bool operator==(const DriveInput&) const = default;
};
// Experimental adapters must match across peers and active vehicle saves.
const char* vehicleModel();
struct RigidState {
    infantry::Frame pose;
    Vec velocity{},spin{};
    bool operator==(const RigidState&) const = default;
};
struct Module { Vec center,half; int part; };
// Compatibility spellings are reserved for diagnostic sources.
enum class VehicleType { direct,walk,utility4x4=direct,btr80=walk };
enum class Station { driver,commander,gunner,passenger };
using Loads=std::vector<float>;
struct VehicleSpec {
    std::shared_ptr<const content::Assembly> assembly;
    struct Hinge { Vec origin; float angle; Vec half; };
    std::array<Hinge,4> hinges{{
        {{1.44f,.54f,.61f},2.25f,{.028f,.37f,.4f}},
        {{1.20f,.02f,.21f},1.14f,{.03f,.289f,.4f}},
        {{.50f,1.18f,1.68f},2.12f,{.32f,.04f,.35f}},
        {{.54f,1.18f,2.54f},1.39f,{.47f,.026f,.28f}}}};
    std::vector<float> gears{2.66f,1.78f,1.3f,1.f,.74f};
    float reverse=2.9f,downshift=.2f,upshift=.6f;
    std::vector<float> steering,parkingTorque;
    std::vector<float> driveWeights;
    float capacityAh{},initialAh{},startAh{},chargeA{};
    float suspensionMin=.16f,suspensionMax=.51f,sag=.115f,damping=1.5f,maxSteer=.56f;
    float aisleHalf=.955f,aisleRear=-1.4f,aisleFront=1.65f;
    float hullDamage=.0001f,moduleDamage=.00095f,leak=.04f;
    std::vector<float> angles;
    bool authored=false;
    int capacity=4;
    bool walkable=false;
    int alternateDriver=-1;
    std::vector<Station> roles;
    Station role(int i) const { return (authored || walkable) ? roles[i] : i==0 ? Station::driver : Station::passenger; }
    float facing(int i) const {
        if(authored) return angles[i];
        if(!walkable || i<4) return 0;
        return (i%2 ? -1.f : 1.f)*infantry::pi*.5f;
    }
    int count=4;
    float secondSteer=0,brake=3200,parking=4300,halfWidth=.97f,halfLength=2.27f;
    Vec lamp{.75f,.41f,2.3f};
    float idleRpm=1000,maxRpm=6000,idleLph=1.152f,loadedLph=17.568f;
    float ambientC=15,operatingC=92,thermalSeconds=180,fuelLitres=74;
    float dryKg=1940,torque=470,radius=.415f,width=.285f,finalDrive=4.1f,reduction=2.3f;
    // Nominal tyre parameters for the simulation, in kilograms and kPa.
    float wheelKg=28,pressure=215,reduced=125;
    float bellyHeight=-.23f,bellyLength=1.4f;
    // Each suspension station supports a strip of belt between neighbouring rollers.
    float trackPitch{};
    std::optional<Vec> hitch,drawbar;
    float swing=1.22f;
    float patchLength(float load,bool soft) const {
        if(trackPitch>0) return trackPitch;
        float reference=dryKg*9.81f/count;
        float area=std::sqrt(reference*std::max(0.f,load))/(1000*(soft ? reduced : pressure));
        return std::clamp(area/width,.18f*radius,.95f*radius);
    }
    bool locking=true,inflation=true,speedAssist=true;
    std::vector<Vec> mounts{{.81f,-.08f,1.42f},{-.81f,-.08f,1.42f},{.81f,-.08f,-1.42f},{-.81f,-.08f,-1.42f}};
    std::vector<Vec> seats{{.44f,.98f,.45f},{-.44f,.98f,.45f},{.44f,.98f,-.43f},{-.44f,.98f,-.43f}};
    int modules=8;
    std::array<Module,24> shell{{
        {{0,0,0},{.96f,.23f,2.27f},0},{{0,.375f,1.585f},{.91f,.16f,.655f},1},
        {{0,.38f,-1.58f},{.84f,.145f,.63f},2},{{0,1.28f,.04f},{.93f,.06f,.93f},0},
        {{.92f,.42f,.04f},{.04f,.19f,.93f},0},{{-.92f,.42f,.04f},{.04f,.19f,.93f},0},
        {{0,.87f,-.87f},{.9f,.36f,.04f},0},{{0,.54f,.89f},{.89f,.12f,.07f},0}}};
};
inline const VehicleSpec utility{};
inline const VehicleSpec carrier=[]{
    VehicleSpec s;
    s.count=8;
    s.mounts.resize(s.count);
    s.capacity=10;
    s.walkable=true;
    s.roles.resize(s.capacity,Station::passenger);
    s.roles[0]=Station::driver;
    s.roles[1]=Station::commander;
    s.roles[2]=Station::gunner;
    s.secondSteer=.34f;
    s.halfWidth=1.45f;
    s.halfLength=3.825f;
    s.lamp={1.035f,.743f,3.73f};
    s.dryKg=13450;
    s.torque=1180;
    s.finalDrive=8.6f;
    s.brake=10200;
    s.parking=13000;
    s.wheelKg=90;
    s.pressure=270;
    s.reduced=150;
    s.bellyHeight=-.18f;
    s.bellyLength=2.9f;
    s.radius=.558f;
    s.width=.355f;
    int i=0;
    for(float z:{2.4f,1.11f,-.69f,-1.98f})
        for(float x:{1.205f,-1.205f}) s.mounts[i++]={x,-.08f,z};
    s.seats={{.50f,.94f,2.03f},{-.50f,.94f,2.03f},{0,1.38f,.82f},{-.85f,.89f,1.24f},
              {.22f,.89f,-.39f},{-.22f,.89f,-.39f},{.22f,.89f,-.89f},{-.22f,.89f,-.89f},
              {.22f,.89f,-1.39f},{-.22f,.89f,-1.39f}};
    // Leave physical gaps for the side entries and roof hatches.
    s.modules=0;
    auto add=[&](Vec p,Vec h,int part=0) { s.shell[s.modules++]={p,h,part}; };
    add({0,-.08f,0},{.89f,.10f,3.48f});
    add({0,.45f,-2.69f},{1.24f,.49f,1.10f},1);
    add({0,.29f,3.14f},{1.09f,.39f,.62f});
    add({0,1.15f,-.70f},{1.08f,.03f,.89f});
    add({0,1.15f,1.49f},{1.08f,.03f,.19f});
    add({0,1.15f,2.46f},{1.08f,.03f,.09f});
    add({0,1.15f,2.03f},{.18f,.03f,.35f});
    add({0,1.44f,.78f},{.56f,.26f,.54f});
    for(float side:{1.f,-1.f}) {
        add({side*1.28f,.57f,-.90f},{.15f,.55f,.71f});
        add({side*1.28f,.57f,1.58f},{.15f,.55f,.97f});
        add({side*.94f,1.15f,1.99f},{.13f,.03f,.38f});
        add({side*.81f,1.15f,.76f},{.26f,.03f,.55f});
    }
    return s;
}();
struct WheelState {
    infantry::Frame pose;
    float travel{},slip{},sideSlip{};
    bool contact{};
    bool operator==(const WheelState&) const = default;
};
// Left and right pairs use the same local pivots for queries and rendering.
enum PanelIndex { upperDoor,lowerDoor,roofHatch,visionCover,panelsPerSide };
struct PanelMotion {
    float amount{};
    bool opened{};
    bool operator==(const PanelMotion&) const = default;
    bool moving() const { return amount!=float(opened); }
};
inline infantry::Frame panelMount(infantry::Frame f,int index,float amount,const VehicleSpec& config) {
    float s=index<panelsPerSide ? 1.f : -1.f;
    const auto& hinge=config.hinges[index%panelsPerSide];
    auto o=hinge.origin;
    f=f.at({o.x*s,o.y,o.z});
    float angle=hinge.angle*amount;
    switch(index%panelsPerSide) {
    case upperDoor: f=f.turn(-s*angle); break;
    case lowerDoor: f=f.tilt(s*angle); break;
    default: f=f.pitch(-angle); break;
    }
    f.x=f.x*s;
    return f;
}
struct Truck {
    std::array<PanelMotion,2*panelsPerSide> panels{};
    std::array<int,4> climbing{};
    float turretYaw{};
    Vec local(Vec point) const {
        Vec d=point-body.pose.o;
        return {infantry::dot(d,body.pose.x),infantry::dot(d,body.pose.y),infantry::dot(d,body.pose.z)};
    }
    infantry::Frame panel(int i) const { return panelMount(body.pose,i,panels[i].amount,spec()); }
    infantry::Frame panelBox(int i) const {
        auto f=panel(i);
        switch(i%panelsPerSide) {
        case upperDoor: return f.at({-.182f,.32f,-.4f}).tilt(-.522f);
        case lowerDoor: return f.at({.12f,.26f,0}).tilt(.43f);
        case roofHatch: return f.at({0,.035f,.35f});
        default: return f.at({0,-.199f,.193f}).pitch(-.8f);
        }
    }
    static constexpr int id=20001;
    int host=id;
    int tow=-1; // Earlier fleet slot, validated by the authority.
    std::shared_ptr<const VehicleSpec> definition;
    RigidState body{{{1,.89f,23}}};
    VehicleType type=VehicleType::direct;
    const VehicleSpec& spec() const { return definition ? *definition : type==VehicleType::walk ? carrier : utility; }
    std::vector<WheelState> wheels;
    std::vector<int> occupants;
    ControlGroup driving{};
    int requestedBy{},requestTicks{};
    bool emergencyAllowed{},operatorIncapacitated{};
    unsigned lastOverride{};
    bool driverSeat(int seatIndex) const {
        return seatIndex>=0 && (!seatIndex || seatIndex==spec().alternateDriver);
    }
    void clearRequest() {requestedBy=requestTicks=0;}
    void reconcileDriver() {
        if(!driving.owner || !driverSeat(seat(driving.owner))) {
            driving.assign(occupants[0]);
            clearRequest();
        }
        if(requestedBy && (!driverSeat(seat(requestedBy)) || requestedBy==driving.owner)) clearRequest();
    }
    Decision handover(int target,std::uint64_t expected,TransferMode mode,const ControlPolicy& policy,
                      bool authorised,unsigned reason) {
        bool eligible=target && driverSeat(seat(target));
        bool consent=authorised && requestedBy==target && requestTicks>0;
        if(mode==TransferMode::emergency && (!emergencyAllowed || !operatorIncapacitated))
            return Decision::denied;
        auto result=driving.change(expected,target,eligible,consent,mode,policy,authorised,reason);
        if(result==Decision::accepted) {
            if(mode!=TransferMode::consent) lastOverride=reason;
            clearRequest();
        }
        return result;
    }
    std::vector<float> condition;
    double fuel=74;
    float temperatureC=15,chargeAh{};
    void startEngine() {
        if(running || fuel<=0 || condition[0]<=0 || condition[1]<=0 || chargeAh<spec().startAh) return;
        chargeAh-=spec().startAh;
        running=true;
    }
    int passenger(bool left) const {
        for(int i=1;i<spec().capacity;++i)
            if(!occupants[i] && (spec().seats[i].x>0)==left) return i;
        return -1;
    }
    float mass=0,rpm{},steer{},shock{};
    Vec centre{};
    Loads loads{};
    float freightKg{},walkingKg{};
    Vec walkingCentre{};
    int reversing{};
    int gear{},direction=1,cargo=-1;
    bool running{},low{},locked{},soft{},park=true,external{};
    Truck() : Truck(VehicleType::direct,{1,.89f,23}) {}
    Truck(VehicleType model,Vec origin,std::shared_ptr<const VehicleSpec> config={},float yaw=0) : definition(config ? std::move(config) :
        installed && installed->chassis && installed->chassis->walkable==(model==VehicleType::walk) ? installed->chassis : nullptr),type(model) {
        body.pose=body.pose.turn(yaw);
        body.pose.o=origin;
        temperatureC=spec().ambientC;
        fuel=spec().fuelLitres;
        chargeAh=spec().initialAh;
        if(spec().walkable) for(int i:{3,7}) panels[i]={1,true};
        wheels.resize(spec().count);
        condition.assign(3+spec().count,1.f);
        occupants.resize(spec().capacity);
        loads.resize(spec().capacity);
        weigh(loads,0);
        for(int i=0;i<spec().count;++i) wheels[i].pose=body.pose.at(spec().mounts[i]-Vec{0,.395f,0});
    }
    bool operator==(const Truck&) const = default;
    int seat(int host) const {
        for(int i=0;i<spec().capacity;++i) if(occupants[i]==host) return i;
        return -1;
    }
    // Jolt and guest steering feedback integrate the same rack rate.
    void steerStep(float axis) {
        float assist=spec().speedAssist ? 1/(1+.055f*speed()) : 1;
        steer+=std::clamp(std::clamp(axis,-1.f,1.f)*assist-steer,-.032f,.032f);
    }
    float speed() const { return infantry::length(body.velocity); }
    void weigh(const Loads& riders,float freight,float walking=0,Vec moment={}) {
        walkingKg=walking;
        walkingCentre=walking>0 ? moment*(1/walking) : Vec{};
        if(riders.empty()) std::fill(loads.begin(),loads.end(),0.f);
        else if(riders.size()!=loads.size()) throw std::invalid_argument("Seat load count");
        else if(&riders!=&loads) loads=riders;
        freightKg=freight;
        float fuelKg=float(fuel)*.83f;
        mass=spec().dryKg+fuelKg+freight+walking;
        moment=moment+Vec{0,.55f*freight,-1.55f*freight-fuelKg};
        for(int i=0;i<spec().capacity;++i) {
            mass+=loads[i];
            moment=moment+(spec().seats[i]-Vec{0,.46f,0})*loads[i];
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
        for(int i=0;i<spec().modules;++i) {
            auto m=spec().shell[i];
            test(body.pose.at(m.center),m.half,m.part);
        }
        if(spec().walkable) for(int i=0;i<int(panels.size());++i) {
            test(panelBox(i),spec().hinges[i%panelsPerSide].half,0);
        }
        for(int i=0;i<spec().count;++i) test(wheels[i].pose,{spec().width*.5f,spec().radius,spec().radius},3+i);
        return best;
    }
    bool touches(Vec p,float height) const {
        auto& f=body.pose;
        if(spec().walkable) for(int i:{0,4}) if(panels[i].amount>0) {
            auto door=panel(i);
            Vec d=p-door.o;
            float level=infantry::dot(d,door.y);
            if(level<.64f && level+height>0 && std::abs(infantry::dot(d,door.z)+.40f)<.60f &&
               std::abs(infantry::dot(d,door.x)+.16f)<.36f) return true;
        }
        for(float h=.2f;h<height+.2f;h+=.32f) {
            Vec d=p+Vec{0,std::min(h,height),0}-f.point({0,.31f,0});
            if(std::abs(infantry::dot(d,f.x))<spec().halfWidth+.32f && std::abs(infantry::dot(d,f.y))<1.25f &&
               std::abs(infantry::dot(d,f.z))<spec().halfLength+.32f) return true;
        }
        return false;
    }
};
// Continuous support motion is explicit. Anonymous obstruction snapshots
// may teleport or reorder, so never infer velocities from their indices.
struct MovingSupport { Vec centre,half,next; float yaw{},nextYaw{}; };
struct RigidWorld;
class VehiclePhysics {
    std::unique_ptr<RigidWorld> runtime;
    Scratch<DriveInput> inputScratch;
public:
    std::vector<DriveInput>& beginInputs() {return inputScratch.beginUse();}
    VehiclePhysics();
    ~VehiclePhysics();
    VehiclePhysics(VehiclePhysics&&) noexcept;
    VehiclePhysics& operator=(VehiclePhysics&&) noexcept;
    Truck truck;
    std::vector<Truck> others;
    std::size_t size() const { return enabled ? 1+others.size() : 0; }
    Truck& at(std::size_t i) { return i ? others.at(i-1) : truck; }
    const Truck* find(int host) const {
        if(!enabled) return nullptr;
        if(truck.host==host) return &truck;
        for(auto& other:others) if(other.host==host) return &other;
        return nullptr;
    }
    void couple(size_t child,int parent);
    void advance(const World&,std::span<DriveInput>,std::span<const Box>,std::span<const MovingSupport> moving={});
    bool enabled{};
    bool operator==(const VehiclePhysics& b) const { return enabled==b.enabled && truck==b.truck && others==b.others; }
    void prepare(const World&);
    std::string suspensionState() const;
    void restoreSuspension(const std::string& saved);
    void step(const World&,DriveInput,std::span<const Box> people);
};
}
