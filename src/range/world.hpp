#pragma once
#include "../fixed_step.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
#include <span>

namespace top::range {
struct Vec {
    float x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(float k) const { return {x*k,y*k,z*k}; }
    bool operator==(const Vec&) const = default;
};
inline float length2(float x, float z) { return x*x + z*z; }
inline float saturate(float x) { return std::clamp(x,0.f,1.f); }
inline float height_node(int ix, int iz) {
    float x = float(ix), z = float(iz);
    float d = std::sqrt(length2(x,z));
    float fade = saturate((d-44)/35);
    // Level service road through the floor of the valley.
    float verge = saturate((std::abs(x)-4)/16);
    return fade*verge*(5 + 3*std::sin(.075f*x+.08f*z) + 2*std::sin(.11f*z-.06f*x)
                 + .7f*std::sin(.25f*x)*std::cos(.23f*z)+.14f*std::sin(x*.91f+z*.38f));
}

// Match the two triangles emitted per two-metre cell, including negative cells.
inline float ground(float x, float z) {
    int i = int(std::floor(x/2))*2, j = int(std::floor(z/2))*2;
    float a = (x-i)/2, b = (z-j)/2;
    auto l = height_node(i,j), r = height_node(i+2,j+2);
    return a >= b ? l*(1-a)+height_node(i+2,j)*(a-b)+r*b
                  : l*(1-b)+height_node(i,j+2)*(b-a)+r*a;
}
struct Box { Vec lo, hi; };
// Entry distance along a finite ray. A parallel ray inside a slab is valid.
inline float boxEntry(Box b, Vec eye, Vec dir, float limit, float near_t=0) {
    if (near_t>limit) return -1;
    auto slab=[&](float lo,float hi,float origin,float v) {
        if (v==0) return origin>=lo && origin<=hi;
        float a=(lo-origin)/v, z=(hi-origin)/v;
        near_t=std::max(near_t,std::min(a,z));
        limit=std::min(limit,std::max(a,z));
        return near_t<=limit;
    };
    return slab(b.lo.x,b.hi.x,eye.x,dir.x) && slab(b.lo.y,b.hi.y,eye.y,dir.y)
        && slab(b.lo.z,b.hi.z,eye.z,dir.z) ? near_t : -1.f;
}
enum Keys : unsigned {
    forward=1, back=2, left=4, right=8, sprint=16, crouch=32, jump=64, reset=128,
    leanLeft=256, leanRight=512, prone=1024
};
constexpr unsigned validKeys=forward|back|left|right|sprint|crouch|jump|reset|leanLeft|leanRight|prone;
struct Input {
    unsigned keys{};
    int mx{}, my{};
    bool observing{};
    bool selectRifle{},selectOptics{},fire{},reload{};
    bool toggleFreeze{},toggleInfantry{};
    bool operator==(const Input&) const = default;
};
struct Player {
    Vec feet{0,0,18}, velocity{};
    float yaw{}, pitch{-.035f}, eye=1.68f;
    bool grounded=true, observing=false;
    bool armed{};
    float aim{},kick{},lowered{};
    float sightAlignment() const { return aim*(1-lowered); }
    static constexpr float zoom=4;
    Vec look() const {
        float v=std::cos(pitch+kick);
        return {std::sin(yaw)*v,std::sin(pitch+kick),-std::cos(yaw)*v};
    }
    float stepOffset{}, lean{};
    float stride{};
    Vec gait{}; // Smoothed local movement, for the visible body only.
    Vec uprightView() const { return feet + Vec{0,eye+stepOffset,0}; }
    Vec lateral() const { return {std::cos(yaw),0,std::sin(yaw)}; }
    // The feet stay planted. The eye follows a torso arc, while the
    // player's head compensates for part of the roll.
    static constexpr float pivot=1.04f;
    static float dip(float offset) {
        return pivot-std::sqrt(pivot*pivot-offset*offset);
    }
    Vec camera() const { return uprightView()+lateral()*lean-Vec{0,dip(lean),0}; }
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
    bool operator==(const Player&) const = default;
};
struct World {
    std::vector<Box> solids;
    static bool overlaps(Vec p,const Box& b) {
        float dx=p.x-std::clamp(p.x,b.lo.x,b.hi.x);
        float dz=p.z-std::clamp(p.z,b.lo.z,b.hi.z);
        return length2(dx,dz)<.32f*.32f;
    }
    bool clear(Vec p, float height) const {
        if (std::abs(p.x)>114 || std::abs(p.z)>114) return false;
        for (const auto& b : solids)
            if (p.y<b.hi.y && p.y+height>b.lo.y && overlaps(p,b)) return false;
        return true;
    }
    float support(Vec p,float ceiling) const {
        float floor=ground(p.x,p.z);
        for (const auto& b:solids)
            if (b.hi.y>floor && b.hi.y<=ceiling && overlaps(p,b)) floor=b.hi.y;
        return floor;
    }
    void updateLean(Player& p,unsigned keys,bool running,std::span<const Box> people={}) const {
        int side=int(bool(keys&leanRight))-int(bool(keys&leanLeft));
        float reach=p.eye<1.f ? .16f : .43f;
        float target=p.grounded && !running ? side*reach : 0;
        float next=p.lean+std::clamp(target-p.lean,-.025f,.025f);
        if (std::abs(next)<.0001f) { p.lean=0; return; }
        // Sweep from the new centre every tick, including turns and stance
        // changes. Testing just the endpoint can put the eye past thin cover.
        Vec origin=p.uprightView(),dir=p.lateral()*(next<0 ? -1.f : 1.f);
        constexpr Vec padding{.18f,.13f,.18f};
        // Invert the arc to intersect the vertical and horizontal
        // intervals. A low sill only blocks once the head dips far enough.
        auto arcDistance=[](float drop) {
            return std::sqrt(drop*(2*Player::pivot-drop));
        };
        float distance=std::abs(next);
        float maxDrop=Player::dip(next);
        auto sweep=[&](const Box& b) {
            float first=origin.y-padding.y-b.hi.y,last=origin.y+padding.y-b.lo.y;
            if (last<0 || first>maxDrop) return;
            float begin=first>0 ? arcDistance(first) : 0;
            float end=last<maxDrop ? std::min(distance,arcDistance(last)) : distance;
            Box bounds{b.lo-padding,b.hi+padding};
            bounds.lo.y=bounds.hi.y=origin.y;
            float entry=boxEntry(bounds,origin,dir,end,begin);
            if (entry>=0) distance=entry;
        };
        for(const auto& b:solids) sweep(b);
        for(const auto& b:people) sweep(b);
        p.lean=std::copysign(distance,next);
    }
    bool tick(Player& p, Input in,std::span<const Box> people={}) const {
        if (in.keys & ~validKeys) return false;
        if (in.keys&reset) { p=Player{}; return true; }
        if (in.selectRifle) p.armed=true;
        if (in.selectOptics) p.armed=false;
        p.observing=in.observing && !p.armed;
        const float sensitivity=.0022f/(p.observing ? Player::zoom : 1+p.sightAlignment()*.55f);
        p.yaw=std::remainder(p.yaw+in.mx*sensitivity,6.2831853f);
        p.pitch=std::clamp(p.pitch-in.my*sensitivity,-1.49f,1.49f);
        auto k=in.keys;
        float eye=(k&prone) ? .42f : (k&crouch) ? 1.05f : 1.68f;
        // Stay low under an obstruction until the next stance fits.
        if (p.eye<1.f && eye>.42f && !clear(p.feet,1.19f)) eye=.42f;
        float next_eye=p.eye+std::clamp(eye-p.eye,-.04f,.04f);
        if (clear(p.feet,next_eye+.14f)) p.eye=next_eye;
        float f=float(bool(k&forward))-float(bool(k&back));
        float s=float(bool(k&right))-float(bool(k&left));
        bool crawling=(k&prone) || p.eye<1.f;
        bool running=(k&sprint) && !(k&crouch) && !crawling && p.eye>=1.66f;
        float speed=running ? 6.4f : 3.6f;
        if ((k&crouch) || p.eye<1.05f) speed=1.8f;
        if (crawling) speed=.85f;
        if (f && s) speed*=.70710678f;
        float c=std::cos(p.yaw), t=std::sin(p.yaw);
        float accel=p.grounded ? .29f : .035f;
        auto& v=p.velocity;
        // Limit the horizontal change as one vector. Independent axis limits
        // would rotate the velocity towards the world diagonal during starts.
        const float target_x=(t*f+c*s)*speed, target_z=(t*s-c*f)*speed;
        const float dx=target_x-v.x, dz=target_z-v.z;
        const float delta=std::sqrt(length2(dx,dz));
        if (delta<=accel) {
            v.x=target_x;
            v.z=target_z;
        } else {
            const float fraction=accel/delta;
            v.x+=dx*fraction;
            v.z+=dz*fraction;
        }
        if ((k&jump) && !crawling && !(k&crouch) && p.grounded) { v.y=3.25f; p.grounded=false; }
        // A grounded cylinder can step onto a low tread, but must fit
        // both above the old footprint and at the new position.
        constexpr float step=.22f;
        Vec previousFeet=p.feet;
        float start=p.feet.y;
        bool onSolid=start>ground(p.feet.x,p.feet.z);
        float body=p.eye+.14f;
        for (int axis=0;axis<2;++axis) {
            Vec q=p.feet;
            float& velocity=axis ? v.z : v.x;
            (axis ? q.z : q.x)+=velocity*.01f;
            float floor=support(q,p.grounded ? start+step : q.y);
            if (p.grounded && floor>=start-step && floor<=start+step) q.y=floor;
            Vec raised{p.feet.x,q.y,p.feet.z};
            // People block horizontal movement but never become stairs.
            bool occupied=std::any_of(people.begin(),people.end(),[&](const Box& b) {
                return q.y<b.hi.y && q.y+body>b.lo.y && overlaps(q,b);
            });
            if (!occupied && clear(q,body) && (q.y<=p.feet.y || clear(raised,body))) p.feet=q;
            else velocity=0;
        }
        if (p.grounded && (onSolid || p.feet.y>ground(p.feet.x,p.feet.z)))
            p.stepOffset+=start-p.feet.y;
        v.y-=.0981f;
        float floor=support(p.feet,p.feet.y);
        Vec q=p.feet;
        q.y=std::max(floor,q.y+v.y*.01f);
        if (clear(q,body)) p.feet=q;
        else v.y=0;
        p.grounded=p.feet.y<=floor;
        if (p.grounded) v.y=0;
        // Ease the view across discrete risers without changing collision.
        p.stepOffset=std::clamp(p.stepOffset*.75f,-.18f,.18f);
        if (std::abs(p.stepOffset)<.0001f ||
            (p.stepOffset>0 && !clear(p.feet,body+p.stepOffset))) p.stepOffset=0;
        Vec travel=p.feet-previousFeet;
        float distance=std::sqrt(length2(travel.x,travel.z));
        Vec motion{};
        if (p.grounded && distance>0) {
            float cycle=crawling ? .84f : running ? 2.55f : (k&crouch) ? 1.12f : 1.72f;
            p.stride=std::fmod(p.stride+distance/cycle,1.f);
            motion=Vec{c*travel.x+t*travel.z,0,t*travel.x-c*travel.z}*
                   (1/std::max(distance,crawling ? .0085f : .018f));
        }
        p.gait=p.gait+(motion-p.gait)*.19f;
        if (length2(p.gait.x,p.gait.z)<.000001f) p.gait={};
        updateLean(p,k,running,people);
        return true;
    }
};

} // namespace top::range
