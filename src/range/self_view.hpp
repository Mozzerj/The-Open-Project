// The inventory menu uses the body preview to select a treatment region under the pointer.
// Session supplies current pose and injuries so the preview matches the simulated character.
#pragma once
#include "session.hpp"

namespace top::range {
// Orthographic inspection pose. Both selection and drawing use the same
// joint frames. Positive rig X is the wearer's left, facing the viewer.
inline const infantry::Pose& inspectionPose() {
    thread_local std::uint64_t revision=UINT64_MAX;
    thread_local infantry::Pose pose{};
    const auto current=installed ? installed->revision : 0;
    if(current==revision) return pose;
    revision=current;
    pose=[] {
        using namespace infantry;
        Motion motion{};
        for(int i:{0,1}) motion.boots[i]=Frame{{i ? .14f : -.14f,.105f,0}}.turn(i ? .11f : -.11f);
        auto p=solvePose(motion,{});
        for(int i:{0,1}) {
            float side=i ? 1.f : -1.f;
            Vec shoulder=p.chest.point({side*.202f,.443f,0});
            p.hand[i]=Frame{{side*.385f,.79f,.075f}};
            solveArm(p,i,shoulder,p.hand[i].o,{side*.42f,-.2f,-1},{1,0,0});
        }
        // Sling the carbine with the muzzle down beside the pack.
        p.weapon=p.chest.at({-.185f,.31f,-.23f}).pitch(1.52f);
        return p;
    }();
    return pose;
}
struct SelfView {
    static constexpr float centre=-632.f,scale=330.f;
    float yaw{};
    bool over{},pressed{},dragged{};
    int startX{},startY{};
    float startYaw{};
    Site hover{},pressedSite{};
    Vec point{},lockedPoint{};
    Selector choice;
    std::array<Options,7> actions{};
    std::uint64_t version{};
    bool busy{};
    Use pending{};
    infantry::Frame camera() const { return infantry::Frame{{0,.9f,0}}.turn(yaw); }
    // Coordinates are centred on the virtual 1600 x 900 inventory.
    void move(int x,int y) {
        over=x>=-784 && x<-480 && y>=-418 && y<354;
        if(pressed && (dragged || std::abs(x-startX)>4 || std::abs(y-startY)>4)) {
            dragged=true;
            yaw=std::remainder(startYaw-(x-startX)*.013f,2*infantry::pi);
        }
        hover=Site::none;
        if(over && !dragged) {
            auto frame=camera();
            Vec origin=frame.point({(x-centre)/scale,-y/scale,2});
            float nearest=4;
            infantry::anatomy(inspectionPose(),[&](const infantry::Section& section) {
                auto local=section.local(origin-section.joint.get().o);
                float t=boxEntry(section.bounds(),local,section.local(frame.z*(-1)),nearest);
                if(t<0 || t>=nearest) return;
                nearest=t;
                hover=infantry::siteOf(section.region,section.side);
                auto offset=section.joint.get().point(section.centre)-frame.o;
                point={centre+infantry::dot(frame.x,offset)*scale,-offset.y*scale,0};
            });
        }
        if(!busy) choice.sync(actions[int(hover)],version);
    }
    void sync(const Simulation& sim,float seconds) {
        version=sim.inventory().revision;
        auto& care=sim.care();
        busy=care.active() && care.current.target.host==Store::player;
        for(int i=1;i<=int(Site::rightLeg);++i) actions[i]=sim.selfOptions(Site(i));
        choice.sync(actions[int(busy ? care.current.target.site : hover)],version,busy);
        choice.advance(seconds);
    }
    void down(int x,int y) {
        if(busy) return;
        pressed=true;
        startX=x;
        startY=y;
        startYaw=yaw;
        pressedSite=hover;
        pending=choice.request();
    }
    void up(Use& use) {
        if(pressed && !dragged && pressedSite==hover && pending.action!=Action::none && pending==choice.request()) {
            use=pending;
            lockedPoint=point;
        }
        pressed=dragged=false;
    }
};
} // namespace top::range
