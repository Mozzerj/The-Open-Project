#pragma once
#include "world.hpp"
#include <array>
#include <cstdint>

namespace top::range::infantry {
constexpr float pi=3.14159265f;
inline float dot(Vec a,Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec cross(Vec a,Vec b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline float length(Vec a) { return std::sqrt(dot(a,a)); }
inline Vec unit(Vec a) { return a*(1/std::max(.000001f,length(a))); }
inline float ease(float t) { t=saturate(t); return t*t*(3-2*t); }
inline Vec blend(Vec a,Vec b,float t) { return a+(b-a)*t; }

// Local +Z faces forward. Each rigid section is authored in its joint frame.
struct Frame {
    Vec o{},x{1,0,0},y{0,1,0},z{0,0,1};
    Vec point(Vec p) const { return o+x*p.x+y*p.y+z*p.z; }
    Frame at(Vec p) const { return {point(p),x,y,z}; }
    Frame turn(float a) const {
        float s=std::sin(a),c=std::cos(a);
        return {o,x*c-z*s,y,z*c+x*s};
    }
    Frame pitch(float a) const {
        float s=std::sin(a),c=std::cos(a);
        return {o,x,y*c+z*s,z*c-y*s};
    }
};
inline Frame limb(Vec a,Vec b,Vec lateral) {
    Vec y=unit(a-b),z=unit(cross(lateral,y));
    return {a,cross(y,z),y,z};
}
// Equal-length two-link chain. The pole chooses which way the joint bends.
inline Vec hinge(Vec a,Vec b,Vec pole,float bone) {
    Vec axis=unit(b-a);
    float h=std::sqrt(std::max(0.f,bone*bone-.25f*dot(b-a,b-a)));
    return (a+b)*.5f+unit(pole-axis*dot(pole,axis))*h;
}
struct Pose {
    Frame pelvis,chest,head,weapon;
    std::array<Frame,2> thigh,shin,boot,sleeve,forearm,hand;
};
struct Step { Vec pos; float yaw; };
inline Step route(int n) {
    int k=(n%32+32)%32;
    int stride=k<16 ? std::min(k,12) : std::max(28-k,0);
    float yaw=(std::clamp(k-12,0,4)+std::clamp(k-28,0,4))*(pi/4);
    return {{-2.35f,0,6.6f+.59f*stride},yaw};
}
inline Frame footprint(int n) {
    auto step=route(n);
    return Frame{step.pos}.turn(step.yaw).at({n%2 ? .115f : -.115f,.105f,0});
}

// The broad movement hull follows the centre of the stride. Shoulder
// sway is confined to the pose used for rendering and contact tests.
inline Vec anchor(int actor,std::int64_t tick) {
    if(actor==1) return {2.35f,0,13.55f};
    int n=int((tick/50)%32);
    Vec a=route(n).pos;
    return blend((route(n-1).pos+a)*.5f,(a+route(n+1).pos)*.5f,float(tick%50)/50);
}

inline Pose animate(int actor,std::int64_t tick,float recoil=0) {
    Pose p;
    float t=float(tick%1600)*.01f;
    float breathing=std::sin(t*pi*.5f);
    float bend=0,raise=0,twist=0,bob=0,lead=0;
    Frame root;
    if (actor==0) {
        // Half-second contacts. Only the airborne foot interpolates.
        int n=int((tick/50)%32);
        float f=float(tick%50)/50, wave=std::sin(pi*f);
        wave*=wave;
        auto a=route(n),b=route(n+1);
        float yaw=(n==31 ? 2*pi : b.yaw);
        root=Frame{anchor(actor,tick)}.turn(a.yaw+(yaw-a.yaw)*ease(f));
        p.boot[n%2]=footprint(n);
        auto from=footprint(n-1),to=footprint(n+1);
        float start=route(n-1).yaw,end=route(n+1).yaw;
        if (end<start) end+=2*pi;
        Vec foot=blend(from.o,to.o,ease(f))+Vec{0,.115f*wave,0};
        p.boot[1-n%2]=Frame{foot}.turn(start+(end-start)*ease(f)).pitch(.24f*wave*std::sin(2*pi*f));
        // Look into each turn before the shoulders and feet follow.
        float turn=std::fmod(t,8.f);
        lead=.61f*(ease((turn-5.4f)/.62f)-ease((turn-7.1f)/.76f));
        twist=.09f*std::cos(2*pi*t);
        bob=.029f*wave;
        root.o=root.o+root.x*(-.036f*std::sin(2*pi*t));
    } else {
        root=Frame{anchor(actor,tick)}.turn(-.48f);
        for(int i:{0,1}) p.boot[i]=root.at({i ? .185f : -.185f,.105f,i ? .14f : -.14f});
        float phase=std::fmod(t,8.f);
        bend=ease((phase-2.7f)/.85f)-ease((phase-5.65f)/.9f);
        raise=ease((phase-1.5f)/.8f)-ease((phase-5.1f)/.65f);
        twist=.12f*std::sin(t*pi*.25f);
        // Pause at each end of a scan instead of rotating constantly.
        lead=.48f*(ease(phase/.45f)-ease((phase-1.06f)/.46f))
            -.54f*(ease((phase-6.1f)/.52f)-ease((phase-7.42f)/.58f));
        root.o=root.o+root.x*(.024f*breathing);
    }
    p.pelvis=root.at({0,.90f+bob-.29f*bend,-.145f*bend}).turn(twist);
    p.chest=p.pelvis.at({0,.085f+.006f*breathing,0}).turn(-1.65f*twist+.28f*lead).pitch(.085f+.34f*bend+.19f*recoil);
    p.head=p.chest.at({0,.64f,.032f}).pitch(-.07f-.31f*bend+.16f*recoil)
        .turn(lead+(actor==0 ? .20f*std::sin(t*pi*.75f) : 0));
    // Both hands attach to the same moving weapon before solving elbows.
    p.weapon=p.chest.at({-.14f+.045f*raise,.335f+.177f*raise,.105f})
        .turn(.84f*(1-raise)).pitch(.39f*(1-raise)-.31f*bend+.24f*recoil);
    for(int i:{0,1}) {
        float sign=i ? 1.f : -1.f;
        Vec hip=p.pelvis.point({sign*.105f,0,0}),ankle=p.boot[i].o;
        Vec knee=hinge(hip,ankle,root.z+root.x*(sign*(.13f+.24f*bend)),.448f);
        p.thigh[i]=limb(hip,knee,root.x);
        p.shin[i]=limb(knee,ankle,root.x);
        Vec shoulder=p.chest.point({sign*.202f,.443f,0});
        p.hand[i]=p.weapon.at(i ? Vec{.024f,-.099f,.456f} : Vec{-.012f,-.145f,.204f});
        Vec wrist=p.hand[i].o;
        Vec elbow=hinge(shoulder,wrist,root.x*(sign*.72f)-root.y-root.z*.3f,.344f);
        p.sleeve[i]=limb(shoulder,elbow,root.x);
        p.forearm[i]=limb(elbow,wrist,root.x);
    }
    return p;
}
} // namespace top::range::infantry
