// frame.hpp and rifle.hpp use this file to collect character commands and equipment-dependent movement state.
// It uses vehicle.hpp to describe vehicle layout, occupant state and component condition.
#pragma once
#include "human.hpp"
#include "vehicle.hpp"
#include "locomotion.hpp"
#include "inventory.hpp"
#include "capabilities.hpp"

namespace top::range {
enum Keys : unsigned {
    forward=1, back=2, left=4, right=8, sprint=16, crouch=32, jump=64, reset=128,
    leanLeft=256, leanRight=512, prone=1024, walkPace=4096, toggleReady=8192,
    fineLeft=1u<<14,fineRight=1u<<15,triggerHeld=1u<<16,focusView=1u<<17,
    changeMode=1u<<18,changeSafety=1u<<19,manualCycle=1u<<20,checkMag=1u<<21,checkChamber=1u<<22,
    zeroUp=1u<<23,zeroDown=1u<<24,zoomIn=1u<<25,zoomOut=1u<<26,backupSight=1u<<27,
    accessory=1u<<28,restWeapon=1u<<29,selectSide=1u<<30,dropReload=1u<<31
};
constexpr unsigned weaponEdges=changeMode|changeSafety|manualCycle|checkMag|checkChamber|zeroUp|zeroDown|zoomIn|zoomOut|backupSight|accessory|restWeapon|selectSide|dropReload;
constexpr unsigned validKeys=weaponEdges|fineLeft|fineRight|triggerHeld|focusView|forward|back|left|right|sprint|crouch|jump|reset|leanLeft|leanRight|prone|walkPace|toggleReady;
struct Input {
    unsigned keys{};
    int mx{}, my{};
    bool observing{};
    bool selectRifle{},selectOptics{},fire{},reload{};
    bool toggleFreeze{},toggleInfantry{};
    Transfer transfer{};
    bool cancelWork{},testInjury{};
    Use use{};
    int stanceSteps{};
    bool freeLook{},vDown{},vReleased{},traverse{};
    bool spaceHeld{},emergency{},rescueDrill{};
    int fine{};
    DriveInput drive{};
    bool panelCursor{},pilotMouse{},centreView{},viewLeft{},viewRight{},viewUp{},viewDown{};
    float lookHorizontal{},lookVertical{},stickYaw{};
    // Live network input must name the driving generation it observed.
    std::uint64_t driveGeneration{};
    bool remoteDrive{},giveUp{};
    bool operator==(const Input&) const = default;
    void consumeEdges() {
        toggleFreeze=toggleInfantry=selectRifle=selectOptics=fire=reload=false;
        transfer={};
        use={};
        drive.panel=Switch::none;
        centreView=drive.hover=drive.setTrim=drive.clearTrim=drive.stopEngine=false;
        drive.trim=drive.sas=drive.ignition=drive.range=drive.lock=drive.pressure=drive.shift=drive.parking=drive.camera=false;
        giveUp=testInjury=emergency=rescueDrill=cancelWork=vReleased=traverse=false;
        mx=my=fine=stanceSteps=0;
        keys&=~(jump|reset|toggleReady|weaponEdges);
    }
    bool discrete() const {
        return fire || reload || cancelWork || transfer.id!=-1 || use.action!=Action::none ||
            selectRifle || selectOptics || vReleased || traverse || emergency || (keys&(jump|toggleReady|weaponEdges)) ||
            drive.panel!=Switch::none || centreView || drive.hover || drive.setTrim || drive.clearTrim || drive.stopEngine || drive.trim || drive.sas || drive.ignition || drive.range || drive.lock || drive.pressure || drive.shift || drive.parking || drive.camera;
    }
};
struct Grasp {
    int id=-1,ticks{},hands{};
    Action action{};
    float load{},yaw{},side=1;
    Vec point[2]{};
    bool operator==(const Grasp&) const = default;
};
struct CharacterMotion {
    Grasp grasp;
    bool seated{},cabin{};
    int vehicleHost{};
    bool aboard() const { return seated || cabin; }
    Vec deck{},aisle{};
    struct Boarding {
        int portal=-1,ticks{};
        bool leaving{};
        Vec outside{},inside{},step{};
        bool operator==(const Boarding&) const = default;
    } boarding;
    float seatLook{};
    bool riding{},rescuing{},lowCarry{};
    int passenger{};
    float rescueSpeed{};
    Vec gripPoints[2]{},passengerEye{};
    bool occupied() const { return aboard() || gripping() || riding || rescuing; }
    bool gripping() const { return grasp.id>=0; }
    Vec feet{0,0,18}, velocity{};
    float yaw{}, pitch{-.035f}, eye=1.68f;
    bool grounded=true, observing=false;
    bool armed{},packed{};
    static constexpr std::array heights{.28f,.42f,.58f,.82f,1.05f,1.28f,1.48f,1.68f,1.78f};
    Traversal crossing{};
    bool sliding{};
    int stumble{};
    float impact{};
    int stance=7,holdTicks{};
    bool adjusting{},ctrlHeld{};
    // Edge-trigger a single traversal request at 180 ms. A failed hold
    // cannot turn into a jump when the key is released.
    void movementKeys(Input& in) {
        if(in.vDown && holdTicks<19 && ++holdTicks==18) in.traverse=true;
        if(in.vReleased && holdTicks<18) in.keys|=jump;
        if(!in.vDown || in.vReleased) holdTicks=0;
    }
    bool panelPointer{};
    float headYaw{},headPitch{};
    bool turned() const { return headYaw!=0 || headPitch!=0; }
    Vec gaze() const {
        float angle=std::clamp(pitch+kick+headPitch,-1.54f,1.54f);
        if(!turned()) return look();
        return {std::sin(yaw+headYaw)*std::cos(angle),std::sin(angle),-std::cos(yaw+headYaw)*std::cos(angle)};
    }
    Vec earAxis() const {
        if(!turned()) return viewRight();
        Vec r{std::cos(yaw+headYaw),0,std::sin(yaw+headYaw)},d=gaze();
        Vec up{-r.z*d.y,r.z*d.x-r.x*d.z,r.x*d.y};
        return r*std::cos(lean*.61f)+up*std::sin(lean*.61f);
    }
    Vec gazeUp() const {
        Vec r=earAxis(),d=gaze();
        return {r.y*d.z-r.z*d.y,r.z*d.x-r.x*d.z,r.x*d.y-r.y*d.x};
    }
    Vec ahead() const { return {std::sin(yaw),0,-std::cos(yaw)}; }
    BodyClearance clearance(Vec at,float height) const { return {at,ahead(),height,packed}; }
    float aim{},kick{},lowered{};
    bool lowReady{};
    float turnLag{},landing{},stepCycle{},reloadPose{};
    bool supported{},recovering{};
    bool pulling() const {
        return !physical.stand() && eye<.46f && length2(velocity.x,velocity.z)>.0001f;
    }
    float shoulderSide() const { return physical.trigger()==1 ? -1.f : 1.f; }
    float weaponZoom=1.55f,focusZoom=1;
    float viewScale() const {return std::max(focusZoom,1+sightAlignment()*(weaponZoom-1));}
    float sightAlignment() const { return turned() ? 0.f : aim*(1-lowered); }
    static constexpr float zoom=4;
    Vec look() const {
        float v=std::cos(pitch+kick);
        return {std::sin(yaw)*v,std::sin(pitch+kick),-std::cos(yaw)*v};
    }
    float stepOffset{}, lean{};
    float stride{};
    infantry::PhysicalCapabilities physical;
    Vec gait{}; // Smoothed local movement, for the visible body only.
    Vec uprightView() const { return feet + Vec{0,eye+stepOffset,0}; }
    Vec lateral() const { return {std::cos(yaw),0,std::sin(yaw)}; }
    // The feet stay planted. The eye follows a torso arc, while the
    // player's head compensates for part of the roll.
    static constexpr float pivot=1.04f;
    static float dip(float offset) {
        return pivot-std::sqrt(pivot*pivot-offset*offset);
    }
    Vec camera() const { return (riding || aboard()) ? passengerEye : uprightView()+lateral()*lean-Vec{0,dip(lean),0}; }
    // Presentation only. Never feed bob into collision, targeting or recoil.
    Vec renderEye() const {
        Vec result=camera();
        if(occupied() || crossing.active() || observing || aim>=1) return result;
        const auto& style=infantry::person().gait;
        float motion=style.cameraBob*std::sqrt(gait.x*gait.x+gait.z*gait.z)*std::sin(12.566371f*stride);
        result.y+=(motion-style.landingDip*landing)*(1-aim);
        return result;
    }
    Vec viewRight() const {
        Vec r=lateral(),d=look();
        Vec up{-r.z*d.y,r.z*d.x-r.x*d.z,r.x*d.y};
        float roll=lean*.61f;
        return r*std::cos(roll)-up*std::sin(roll);
    }
    Vec viewUp() const {
        Vec r=viewRight(),d=look();
        return {r.y*d.z-r.z*d.y,r.z*d.x-r.x*d.z,r.x*d.y-r.y*d.x};
    }
    bool operator==(const CharacterMotion&) const = default;
};
using Player=CharacterMotion;
} // namespace top::range
