// audio_events.hpp and soldier.hpp use this file to sample the training patrol route and guard pose.
// It uses animation.hpp to solve a shared skeleton for world and first-person poses.
#pragma once
#include "animation.hpp"

namespace top::range::infantry {
// Only this fixture defines the route and scan. Identity never selects a clip.
enum class Role { patrol, guard, casualty };
inline int strideTicks=50, cycleTicks=1600;
inline int stepsPerCycle() { return 2*(human.steps+4); }
struct Step { Vec pos; float yaw; };
inline Step route(int n) {
    int period=stepsPerCycle(),half=period/2;
    int k=(n%period+period)%period;
    int stride=k<half ? std::min(k,human.steps) : std::max(period-4-k,0);
    float yaw=(std::clamp(k-human.steps,0,4)+std::clamp(k-period+4,0,4))*(pi/4);
    return {Frame{human.patrol}.turn(human.patrolYaw).point({0,0,human.stride*stride}),human.patrolYaw+yaw};
}
inline Frame footprint(int n) {
    auto step=route(n);
    return Frame{step.pos}.turn(step.yaw).at({(n%2 ? .5f : -.5f)*human.stanceWidth,.105f,0});
}

// The broad movement hull follows the centre of the stride. Shoulder
// sway is confined to the pose used for rendering and contact tests.
inline Vec anchor(Role actor,std::int64_t tick) {
    if(actor==Role::casualty) return human.casualty;
    if(actor==Role::guard) return human.guard;
    int n=int((tick/strideTicks)%stepsPerCycle());
    Vec a=route(n).pos;
    return blend((route(n-1).pos+a)*.5f,(a+route(n+1).pos)*.5f,float(tick%strideTicks)/strideTicks);
}

inline Motion sampleMotion(Role actor,std::int64_t tick) {
    std::array<Frame,2> boots;
    float t=float(tick%cycleTicks)*.01f;
    float breathing=std::sin(t*pi*.5f);
    float bend=0,raise=0,twist=0,bob=0,lead=0;
    Frame root;
    if (actor==Role::patrol) {
        // Half-second contacts. Only the airborne foot interpolates.
        int n=int((tick/strideTicks)%stepsPerCycle());
        float f=float(tick%strideTicks)/strideTicks, wave=std::sin(pi*f);
        wave*=wave;
        auto a=route(n),b=route(n+1);
        float yaw=(n==31 ? 2*pi : b.yaw);
        root=Frame{anchor(actor,tick)}.turn(a.yaw+(yaw-a.yaw)*ease(f));
        boots[n%2]=footprint(n);
        auto from=footprint(n-1),to=footprint(n+1);
        float start=route(n-1).yaw,end=route(n+1).yaw;
        if (end<start) end+=2*pi;
        Vec foot=blend(from.o,to.o,ease(f))+Vec{0,human.lift*wave,0};
        boots[1-n%2]=Frame{foot}.turn(start+(end-start)*ease(f)).pitch(.24f*wave*std::sin(2*pi*f));
        // Look into each turn before the shoulders and feet follow.
        float turn=std::fmod(t,cycleTicks*.005f)*1600/cycleTicks;
        lead=.61f*(ease((turn-5.4f)/.62f)-ease((turn-7.1f)/.76f));
        twist=.09f*std::cos(2*pi*t);
        bob=human.bob*wave;
        root.o=root.o+root.x*(-human.sway*std::sin(2*pi*t));
    } else {
        root=Frame{anchor(actor,tick)}.turn(human.guardYaw);
        for(int i:{0,1}) boots[i]=root.at({i ? .185f : -.185f,.105f,i ? .14f : -.14f});
        float phase=std::fmod(t,8.f);
        bend=ease((phase-2.7f)/.85f)-ease((phase-5.65f)/.9f);
        raise=ease((phase-1.5f)/.8f)-ease((phase-5.1f)/.65f);
        twist=.12f*std::sin(t*pi*.25f);
        // Pause at each end of a scan instead of rotating constantly.
        lead=.48f*(ease(phase/.45f)-ease((phase-1.06f)/.46f))
            -.54f*(ease((phase-6.1f)/.52f)-ease((phase-7.42f)/.58f));
        lead*=human.scanScale;
        root.o=root.o+root.x*(.024f*breathing);
    }
    float gaze=actor==Role::patrol ? .20f*std::sin(t*pi*.75f) : 0;
    return {root,boots,breathing,bend,raise,twist,bob,lead,gaze};
}

inline Pose animate(Role actor,std::int64_t tick,const Response& reaction={}) {
    return solvePose(sampleMotion(actor,tick),reaction);
}
} // namespace top::range::infantry
