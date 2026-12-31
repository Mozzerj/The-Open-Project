// VehiclePhysics and crew actions share chassis settings, occupant state and component condition.
// Soil supplies contact properties. Physical objects provide obstacles and cargo.
#pragma once
#include "bindings.hpp"
#include "../game/characters/control.hpp"
#include "../engine/core/memory.hpp"
#include "physical_objects.hpp"
#include "soil.hpp"
#include "profile.hpp"
#include "../game/vehicles/service.hpp"
#include <memory>

namespace top::content {struct Assembly;}
namespace top::range {
inline thread_local double vehicleStepMs{};
struct World;
// Compiled once per aircraft. Component references are damage-zone indices.
enum class Switch { none,bus,light,brighter,dimmer,zoomIn,zoomOut,orient,ack,engine,sas,pedal,hover };
struct Interior {
    struct Door {Vec centre,half,slide;float rate;};
    enum Page {flight,systems,map,rotor,fuel,altitude};
    struct Display {Page page;Vec centre;float width,height,low,high;int slot,sensor,period;bool metric;};
    struct Button {Switch command;Vec centre;};
    std::vector<Door> doors;
    std::vector<int> access;
    std::vector<Display> screens;
    std::vector<Button> switches;
    std::vector<Vec> points;
    Vec stick,lever,pedals,lamp;
    float intensity{};
    int stations{},generator{};
    float load{},cutIn{},fuelLimit{},rotorLimit{},mapRange{},clearance{};
    bool hud{},navigation{};
};
struct AvionicsState {
    bool bus=true,light{},north=true,powered{},generating{};
    int brightness=4,zoom{},alarms{},accepted{};
    float pedals{};
    bool operator==(const AvionicsState&)const=default;
};
struct Rotorcraft {
    std::shared_ptr<const Interior> interior;
    struct Motor {int slot;float watts,idle,full;};
    std::vector<Motor> engines;
    int main{},tail{},gear{},stabiliser{},blades{},tailBlades{};
    Vec hub{},fan{},drag{},tank{},cargo{};
    float radius{},tailRadius{},rpm{},inertia{},maxLift{},cyclic{},tailForce{},spool{},friction{};
    float response{},induced{},profile{},effect{},vortex{},autorotate{},assist{},damping{},density{},tailRatio{};
    float collectiveRate=.28f,hoverSpeed=12,hoverGain=.3f;
    bool allowHover=false,allowTrim=true,allowPedal=true,allowSas=true;
    bool trim{},sas{};
};
struct RotorState {
    float collective{},spool{},speed{},angle{},tailAngle{},inflow{},pitch{},roll{},power{},lift{},vortex{},ground{},autoPower{};
    Vec target{};
    float trimPitch{},trimRoll{},hoverPower{};
    bool trim{},sas{},hover{},forceHeld{},centring{};
    bool operator==(const RotorState&)const=default;
};
// Fixed surfaces and gear pivots are shared. Each airframe keeps only
// actuator positions and the latest indications for its pilot.
struct FixedWing {
    struct Surface {
        Vec centre;
        float area{},slope{},incidence{},stall{},induced{},pitch{},roll{},yaw{};
        bool vertical{};
        std::string mesh;
        // An attached section can carry a movable part of a larger panel.
        // With that part gone the fixed area still contributes lift and drag.
        int section=-1;
        float retainedArea{};
    };
    struct Leg {float pitch{},roll{},door{}; std::string doorMesh; Vec pivot{};};
    std::vector<Surface> surfaces;
    float dragArea{},gearArea{},rate{};
    std::vector<Leg> legs;
    float taxiThrust{},gearSeconds{};
};
// Collision and rendering share one hinge path. The leg clears the bay
// before the door moves. On extension the same motion runs backwards.
inline constexpr float gearClearance=.82f;
inline float gearFold(float t) { return infantry::ease(t/gearClearance); }
inline infantry::Frame gearPivot(const infantry::Frame& deployed,const FixedWing::Leg& leg,float t) {
    float fold=gearFold(t);
    return deployed.pitch(fold*leg.pitch).tilt(fold*leg.roll);
}
struct FlightState {
    float elevator{},aileron{},rudder{},airspeed{},alpha{},retraction{};
    bool operator==(const FlightState&) const = default;
};
struct DriveInput {
    Switch panel{};
    float throttle{},steer{},brake{};
    bool ignition{},range{},lock{},pressure{},shift{},parking{},camera{},handbrake{},reverse{};
    float collective{},pedal{};
    float lever=-1;
    bool trim{},sas{},hover{},setTrim{},forceTrim{},clearTrim{},stopEngine{};
    float elevator{},aileron{};
    bool gearUp{};
    bool operator==(const DriveInput&) const = default;
};
struct Module { Vec center,half; int part; };
// Compatibility spellings are reserved for diagnostic sources.
enum class VehicleType { direct,walk,utility4x4=direct,btr80=walk };
enum class Station { driver,commander,gunner,passenger };
using Loads=std::vector<float>;
struct VehicleSpec {
    std::shared_ptr<const sim::Set> responses;
    const sim::Response* curve(sim::Stage key) const {return responses?(*responses)[key].get():nullptr;}
    std::shared_ptr<const Rotorcraft> aircraft;
    std::shared_ptr<const FixedWing> wing;
    DamageProfile damage;
    ServiceProfile service;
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
    // A thrust-driven chassis rolls on unpowered wheels. Content may
    // specify independent leg sizes, brakes and design loads in kilograms.
    float thrustN{};
    Vec dryCentre{};
    std::vector<float> radii,brakeTorque,springMass;
    float wheelRadius(int i) const {return radii.empty()?radius:radii[i];}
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
    // Compile the package angles once. Frame extraction only rotates the axis.
    float lampPower=215, lampDip=.095f, lampInner=.985f, lampOuter=.84f;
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
    float patchLength(float load,bool soft,int i=0) const {
        if(trackPitch>0) return trackPitch;
        float reference=springMass.empty()?dryKg*9.81f/count:springMass[i]*9.81f;
        float area=std::sqrt(reference*std::max(0.f,load))/(1000*(soft ? reduced : pressure));
        return std::clamp(area/width,.18f*wheelRadius(i),.95f*wheelRadius(i));
    }
    bool locking=true,inflation=true,speedAssist=true;
    std::vector<Vec> mounts{{.81f,-.08f,1.42f},{-.81f,-.08f,1.42f},{.81f,-.08f,-1.42f},{-.81f,-.08f,-1.42f}};
    std::vector<Vec> seats{{.44f,.98f,.45f},{-.44f,.98f,.45f},{.44f,.98f,-.43f},{-.44f,.98f,-.43f}};
    int modules=8;
    std::vector<Module> shell{
        {{0,0,0},{.96f,.23f,2.27f},0},{{0,.375f,1.585f},{.91f,.16f,.655f},1},
        {{0,.38f,-1.58f},{.84f,.145f,.63f},2},{{0,1.28f,.04f},{.93f,.06f,.93f},0},
        {{.92f,.42f,.04f},{.04f,.19f,.93f},0},{{-.92f,.42f,.04f},{.04f,.19f,.93f},0},
        {{0,.87f,-.87f},{.9f,.36f,.04f},0},{{0,.54f,.89f},{.89f,.12f,.07f},0}};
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
    s.shell.resize(24);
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
// Mission guidance is written by the authority. A blank label hides it on the map.
struct FlightCue {
    Vec target{};
    std::array<char,20> label{};
    int delivered{};
    bool operator==(const FlightCue&) const=default;
};
struct Truck {
    FlightCue guidance{};
    AvionicsState avionics;
    const Interior* cabinLayout()const{return spec().aircraft?spec().aircraft->interior.get():nullptr;}
    RotorState rotor{};
    FlightState flight{};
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
    std::vector<SectionState> sections;
    std::vector<LooseSection> loose;
    float suppressant{};
    ServiceState service;
    int panelSlot(int i) const {return 3+spec().count+i;}
    Vec attachment(int n) const {
        auto& p=spec().service.points.at(n);
        return missing(p.part)?sectionFrame(p.part).point(p.at-spec().damage.zones[p.part].centre):body.pose.point(p.at);
    }
    bool missing(int i) const {return !sections.empty() && sections.at(i).detached>=0;}
    float function(int i) const {return i<0 ? 1.f : missing(i) ? 0.f : condition.at(i);}
    bool validPieces() const {
        for(int i=0;i<int(loose.size());++i) {
            int root=loose[i].root;
            if(root<0 || root>=int(sections.size()) || sections[root].detached!=i ||
                !spec().damage.zones[root].strength) return false;
        }
        for(int i=0;i<int(sections.size());++i) {
            int k=sections[i].detached;
            if(k< -1 || k>=int(loose.size())) return false;
            int parent=spec().damage.zones[i].parent;
            if(k>=0 && loose[k].root==i) continue;
            if(k!=(parent<0?-1:sections[parent].detached)) return false;
        }
        return true;
    }
    bool usablePanel(int i) const {return sections.empty() || function(panelSlot(i))>0;}
    float output(int slot) const {
        float result=1;
        for(int i=slot;i>=0;i=spec().damage.zones[i].input) {
            if(i==2) return fuel>0 && !missing(i) ? result : 0;
            result*=function(i);
        }
        return result;
    }
    float driveOutput() const {
        if(sections.empty()) return condition[1];
        return output(spec().damage.drive);
    }
    void separate(int root);
    void damageStep(float dt);
    // Inputs are normalised gameplay loads. Armour absorbs the first portion.
    // Functional failure and breakage use independent response scales.
    float impact(int i,float load) {
        const auto& profile=spec().damage;
        if(profile.mode==DamageMode::disabled || !(load>0) || missing(i)) return 0;
        if(profile.mode==DamageMode::threshold) i=0;
        auto law=spec().curve(sim::damage);
        if(sections.empty()) {
            if(law)load=(*law)(load);
            condition.at(i)=saturate(condition.at(i)-load);
            return load;
        }
        const auto& z=profile.zones.at(i);
        auto& state=sections.at(i);
        float loss=std::max(0.f,load-z.armour)/z.resistance;
        if(law && loss>0)loss=(*law)(loss);
        if(!loss) return 0;
        condition[i]=saturate(condition[i]-loss);
        state.dent=std::min(profile.dent,state.dent+profile.dent*loss);
        if(z.ignition>0 && loss>=z.ignition && !state.spent) state.fire=1;
        if(z.strength>0) {
            state.bond=saturate(state.bond-loss/z.strength);
            if(!state.bond) separate(i);
        }
        if(!engineAvailable()) running=false;
        return loss;
    }
    float strike(int slot,float speed) {
        bool hull=slot==0 || spec().damage.mode==DamageMode::threshold;
        return impact(slot,speed*(hull?spec().hullDamage:spec().moduleDamage));
    }
    double fuel=74;
    float temperatureC=15,chargeAh{};
    bool engineAvailable() const {
        if(auto* a=spec().aircraft.get())return fuel>0 && function(0)>0 && std::any_of(a->engines.begin(),a->engines.end(),[&](auto& e){return output(e.slot)>0;});
        return fuel>0 && function(1)>0 && (spec().damage.mode!=DamageMode::threshold || condition[0]>0);
    }
    void startEngine() {
        if(running || !engineAvailable() || !function(spec().damage.battery) || chargeAh<spec().startAh) return;
        chargeAh-=spec().startAh;
        running=true;
    }
    bool seatEnabled(int i) const {return !service.cargoLayout || i!=spec().service.foldSeat;}
    bool rackEnabled() const {return spec().service.foldSeat<0 || service.cargoLayout;}
    int passenger(bool left) const {
        for(int i=1;i<spec().capacity;++i)
            if(seatEnabled(i) && !occupants[i] && (spec().seats[i].x>0)==left) return i;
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
        if(auto* a=spec().aircraft.get()){rotor.trim=a->trim;rotor.sas=a->sas;}
        temperatureC=spec().ambientC;
        fuel=spec().fuelLitres;
        chargeAh=spec().initialAh;
        if(spec().walkable) for(int i:{3,7}) panels[i]={1,true};
        wheels.resize(spec().count);
        const auto& profile=spec().damage;
        condition.assign(profile.zones.empty()?3+spec().count:profile.zones.size(),1.f);
        sections.resize(profile.zones.size());
        for(size_t i=0;i<sections.size();++i) sections[i].resource=profile.zones[i].capacity;
        suppressant=profile.suppression;
        auto& a=spec().service;
        service={{},-1,0,0,{},a.fuel,a.supply,a.charge,a.foam,a.kits};
        occupants.resize(spec().capacity);
        loads.resize(spec().capacity);
        weigh(loads,0);
        float length=spec().thrustN>0?spec().suspensionMax-spec().sag:.395f;
        for(int i=0;i<spec().count;++i) wheels[i].pose=body.pose.at(spec().mounts[i]-Vec{0,length,0});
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
        auto* a=spec().aircraft.get();
        float fuelKg=float(fuel)*(a?a->density:.83f);
        mass=spec().dryKg+fuelKg+freight+walking;
        if(spec().thrustN>0)moment=moment+spec().dryCentre*spec().dryKg;
        moment=moment+(a?a->cargo*freight+a->tank*fuelKg:Vec{0,.55f*freight,-1.55f*freight-fuelKg});
        for(int i=0;i<spec().capacity;++i) {
            mass+=loads[i];
            moment=moment+(spec().seats[i]-Vec{0,.46f,0})*loads[i];
        }
        if(!loose.empty()) for(size_t i=0;i<sections.size();++i) if(sections[i].detached>=0) {
            const auto& z=spec().damage.zones[i];
            mass-=z.mass;
            moment=moment-z.centre*z.mass;
        }
        centre=moment*(1/mass);
    }
    float trace(Vec eye,Vec dir,float limit,float minimum,int& part,Vec* normal=nullptr) const {
        float best=-1;
        auto test=[&](infantry::Frame f,Vec h,int index) {
            auto axes=[&](Vec v){return Vec{infantry::dot(v,f.x),infantry::dot(v,f.y),infantry::dot(v,f.z)};};
            float d=boxEntry({h*(-1),h},axes(eye-f.o),axes(dir),limit,minimum);
            if(d>=0 && (best<0 || d<best)) {
                best=d; part=index;
                if(normal) {
                    auto p=axes(eye-f.o+dir*d);
                    Vec gap{h.x-std::abs(p.x),h.y-std::abs(p.y),h.z-std::abs(p.z)};
                    *normal=gap.x<=gap.y && gap.x<=gap.z ? f.x*std::copysign(1.f,p.x) :
                        gap.y<=gap.z ? f.y*std::copysign(1.f,p.y) : f.z*std::copysign(1.f,p.z);
                }
            }
        };
        for(int i=0;i<spec().modules;++i) {
            auto m=spec().shell[i];
            if(!missing(m.part)) test(body.pose.at(m.center),m.half,m.part);
        }
        if(auto c=cabinLayout())for(size_t i=0;i<c->doors.size();++i){
            auto& d=c->doors[i];
            test(body.pose.at(d.centre+d.slide*panels[i].amount),d.half,0);
        }
        if(spec().walkable) for(int i=0;i<int(panels.size());++i) {
            if(!missing(panelSlot(i))) test(panelBox(i),spec().hinges[i%panelsPerSide].half,sections.empty()?0:panelSlot(i));
        }
        for(int i=0;i<spec().count;++i) if(flight.retraction<1 && !missing(3+i)) test(wheelFrame(i),{spec().width*.5f,spec().wheelRadius(i),spec().wheelRadius(i)},3+i);
        for(int i=panelSlot(spec().walkable?8:0);i<int(sections.size());++i) {
            const auto& z=spec().damage.zones[i];
            if(z.half.x && !missing(i)) test(body.pose.at(z.centre),z.half,i);
        }
        for(auto& piece:loose) test(piece.body.pose,spec().damage.zones[piece.root].half,-2-piece.root);
        return best;
    }
    infantry::Frame sectionFrame(int i) const {
        const auto& zones=spec().damage.zones;
        if(!missing(i)) return body.pose.at(zones[i].centre);
        const auto& part=loose.at(sections[i].detached);
        return part.body.pose.at(zones[i].centre-zones[part.root].centre);
    }
    // Use the collision box frame on both sides of separation.
    infantry::Frame impactFrame(int i) const {
        if(!missing(i)) {
            if(i>=3 && i<panelSlot(0)) return wheelFrame(i-3);
            if(spec().walkable && i>=panelSlot(0) && i<panelSlot(8)) return panelBox(i-panelSlot(0));
        }
        return i<int(spec().damage.zones.size())?sectionFrame(i):body.pose;
    }
    infantry::Frame wheelFrame(int i) const {
        if(missing(3+i)) return sectionFrame(3+i);
        auto pose=wheels[i].pose;
        if(flight.retraction<=0) return pose;
        // Hits and rendering use the same hinge, actual extension and spin.
        const auto& cfg=spec().wing->legs[i];
        const auto& f=body.pose;
        const auto pivot=gearPivot(f.at(cfg.pivot),cfg,flight.retraction);
        auto rotate=[&](Vec d){
            return pivot.x*infantry::dot(f.x,d)+pivot.y*infantry::dot(f.y,d)+pivot.z*infantry::dot(f.z,d);
        };
        return {pivot.o+rotate(pose.o-pivot.o),rotate(pose.x),rotate(pose.y),rotate(pose.z)};
    }
    infantry::Frame visiblePanel(int i) const {
        if(!missing(panelSlot(i))) return panel(i);
        // Reconstruct the mesh pivot from the detached physical box.
        auto f=sectionFrame(panelSlot(i));
        if(i>=panelsPerSide) f.x=f.x*(-1);
        switch(i%panelsPerSide) {
        case upperDoor: return f.tilt(.522f).at({.182f,-.32f,.4f});
        case lowerDoor: return f.tilt(-.43f).at({-.12f,-.26f,0});
        case roofHatch: return f.at({0,-.035f,-.35f});
        default: return f.pitch(.8f).at({0,.199f,-.193f});
        }
    }
    bool touches(Vec p,float height) const {
        for(const auto& piece:loose) {
            const auto& z=spec().damage.zones[piece.root];
            auto d=piece.body.pose.o-p;
            if(d.y+z.half.y>0 && d.y-z.half.y<height && length2(d.x,d.z)<std::pow(std::max(z.half.x,z.half.z)+.28f,2)) return true;
        }
        auto& f=body.pose;
        if(spec().walkable) for(int i:{0,4}) if(!missing(panelSlot(i)) && panels[i].amount>0) {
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
// A detached subtree has one body. Never transfer an already separated child twice.
inline void Truck::separate(int root) {
    const auto& zones=spec().damage.zones;
    if(missing(root) || !zones.at(root).strength) return;
    auto pose=body.pose.at(zones[root].centre);
    if(root>=3 && root<panelSlot(0)) pose=wheelFrame(root-3);
    if(spec().walkable && root>=panelSlot(0) && root<panelSlot(8)) pose=panelBox(root-panelSlot(0));
    // A mirrored panel basis cannot be represented by a Jolt quaternion.
    pose.x=infantry::cross(pose.y,pose.z);
    std::vector<int> branch;
    float kg=0;
    for(int i=0;i<int(sections.size());++i) if(!missing(i))
        for(int k=i;k>=0;k=zones[k].parent) if(k==root) {
            branch.push_back(i);
            kg+=zones[i].mass;
            break;
        }
    bool carriesFuel=std::find(branch.begin(),branch.end(),2)!=branch.end();
    if(carriesFuel) kg+=float(fuel)*.83f;
    Vec velocity=body.velocity+infantry::cross(body.spin,pose.o-body.pose.point(centre));
    int index=int(loose.size());
    loose.push_back({root,{pose,velocity,body.spin},kg});
    if(carriesFuel) {sections[2].resource=float(fuel);fuel=0;running=false;}
    for(int i:branch) {
        sections[i].detached=index;
        if(i>=3 && i<panelSlot(0)) wheels[i-3].contact=false;
        if(spec().walkable && i>=panelSlot(0) && i<panelSlot(8)) panels[i-panelSlot(0)]={1,true};
    }
    weigh(loads,freightKg,walkingKg,walkingCentre*walkingKg);
}
// Secondary effects run on the authority even when a rig is parked.
// Only authored parent links conduct heat. Empty stores cannot ignite twice.
inline void Truck::damageStep(float dt) {
    const auto& d=spec().damage;
    if(d.mode!=DamageMode::components) return;
    if(temperatureC>d.overheat && !sections.empty())
        condition[1]=saturate(condition[1]-dt*d.thermalLoss);
    for(int i=0;i<int(sections.size());++i) {
        auto& s=sections[i];
        auto& z=d.zones[i];
        s.resource=std::max(0.f,s.resource-z.loss*(1-condition[i])*dt);
        if(!s.fire) continue;
        float used=std::min(suppressant,dt);
        suppressant-=used;
        s.fire=saturate(s.fire-used*2);
        if(!s.fire) continue;
        if(z.kind=="ammunition" && !s.spent && s.resource>0) {
            s.spent=true;
            float energy=s.resource*z.heat;
            s.resource=0;
            if(z.parent>=0 && sections[z.parent].detached==s.detached) impact(z.parent,energy);
        }
        if(i==2 && !missing(i)) {
            fuel=std::max(0.,fuel-d.burnRate*dt);
            if(!fuel) s.fire=0;
        } else if(s.resource>0) s.resource=std::max(0.f,s.resource-d.burnRate*dt);
        else s.fire=saturate(s.fire-dt*d.fireRate);
        float dose=s.fire*dt;
        condition[i]=saturate(condition[i]-dose*d.fireRate);
        if(!missing(i)) temperatureC=std::min(2000.f,temperatureC+z.heat*dose);
        if(z.spread>0) for(int k=0;k<int(sections.size());++k)
            if((z.parent==k || d.zones[k].parent==i || d.zones[k].input==i) && sections[k].detached==s.detached &&
                d.zones[k].ignition>0 && !sections[k].spent)
                sections[k].fire=saturate(sections[k].fire+z.spread*dose);
    }
}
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
        if(!enabled || !host) return nullptr;
        if(truck.host==host) return &truck;
        for(auto& other:others) if(other.host==host) return &other;
        return nullptr;
    }
    Truck* find(int host) {return const_cast<Truck*>(static_cast<const VehiclePhysics&>(*this).find(host));}
    const Truck& at(size_t i) const {return i?others.at(i-1):truck;}
    const Truck* carriedLine(int host) const {
        if(host) for(size_t i=0;i<size();++i) if(at(i).service.line.porter==host) return &at(i);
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
