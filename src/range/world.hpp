#pragma once
#include "player.hpp"
#include <span>
#include <vector>

namespace top::range {
struct Terrain {
    float (&node)(int,int);
    float limit;
    // Match the two triangles emitted per two-metre cell, including negative cells.
    float ground(float x, float z) const {
        int i = int(std::floor(x/2))*2, j = int(std::floor(z/2))*2;
        float a = (x-i)/2, b = (z-j)/2;
        auto l = node(i,j), r = node(i+2,j+2);
        return a >= b ? l*(1-a)+node(i+2,j)*(a-b)+r*b
                      : l*(1-b)+node(i,j+2)*(b-a)+r*a;
    }
};
enum class Access { denied,backpack,full };
enum class Subject { hostile,friendly,surrendered,unconscious,dead };
struct EquipmentRules {
    std::array<Access,5> permissions{Access::denied,Access::backpack,Access::full,Access::full,Access::full};
    Access operator()(Subject s) const { return permissions.at(int(s)); }
};
struct World {
    EquipmentRules equipment;
    std::optional<Vec> supplyAnchor;
    bool injuryDrill{};
    bool basicCare=true;
    bool casualty{};
    Terrain terrain;
    explicit World(Terrain surface) : terrain(surface) {}
    std::vector<Box> solids;
    static bool overlaps(Vec p,const Box& b) {
        float dx=p.x-std::clamp(p.x,b.lo.x,b.hi.x);
        float dz=p.z-std::clamp(p.z,b.lo.z,b.hi.z);
        return length2(dx,dz)<.32f*.32f;
    }
    bool clear(Vec p, float height) const {
        if (std::abs(p.x)>terrain.limit || std::abs(p.z)>terrain.limit) return false;
        for (const auto& b : solids)
            if (p.y<b.hi.y && p.y+height>b.lo.y && overlaps(p,b)) return false;
        return true;
    }
    float support(Vec p,float ceiling) const {
        float floor=terrain.ground(p.x,p.z);
        for (const auto& b:solids)
            if (b.hi.y>floor && b.hi.y<=ceiling && overlaps(p,b)) floor=b.hi.y;
        return floor;
    }
    // Only a horizontal surface under the fore-end can carry the load.
    bool rifleRest(const Player& p) const {
        if(!p.grounded || length2(p.velocity.x,p.velocity.z)>.01f) return false;
        Vec probe=p.camera()+p.look()*.48f+p.viewRight()*(.16f*p.shoulderSide()*(1-p.aim))
                  -p.viewUp()*(.17f-.10f*p.aim);
        auto fits=[&](float top){ return probe.y>=top+.035f && probe.y<=top+.36f; };
        if(fits(terrain.ground(probe.x,probe.z))) return true;
        for(const auto& b:solids)
            if(probe.x>=b.lo.x && probe.x<=b.hi.x && probe.z>=b.lo.z && probe.z<=b.hi.z && fits(b.hi.y))
                return true;
        return false;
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
    bool tick(Player& p, Input in,std::span<const Box> people={},float loadKg=0) const {
        if (in.keys & ~validKeys) return false;
        if (in.keys&reset) { p=Player{}; return true; }
        if (in.selectRifle) p.armed=true;
        if (in.selectOptics) p.armed=false;
        p.observing=in.observing && !p.armed;
        const float sensitivity=.0022f/(p.observing ? Player::zoom : 1+p.sightAlignment()*.55f);
        p.yaw=std::remainder(p.yaw+in.mx*sensitivity,6.2831853f);
        p.pitch=std::clamp(p.pitch-in.my*sensitivity,-1.49f,1.49f);
        auto k=in.keys;
        const auto& limits=p.physical;
        if(!limits.stand()) {
            k|=prone;
            p.recovering=true;
        }
        if(p.recovering && limits.stand()) k&=~(jump|sprint);
        if(!limits.athletic()) k&=~(jump|sprint);
        float eye=(k&prone) ? .42f : (k&crouch) ? 1.05f : 1.68f;
        // Stay low under an obstruction until the next stance fits.
        if (p.eye<1.f && eye>.42f && !clear(p.feet,1.19f)) eye=.42f;
        float rise=p.recovering ? .012f : .04f;
        float next_eye=p.eye+std::clamp(eye-p.eye,-.04f,rise);
        if (clear(p.feet,next_eye+.14f)) p.eye=next_eye;
        if(p.eye>=1.68f && limits.stand()) p.recovering=false;
        float f=float(bool(k&forward))-float(bool(k&back));
        float s=float(bool(k&right))-float(bool(k&left));
        bool crawling=(k&prone) || p.eye<1.f;
        bool running=(k&sprint) && !(k&crouch) && !crawling && p.eye>=1.66f;
        float speed=running ? 6.4f : 3.6f;
        if ((k&crouch) || p.eye<1.05f) speed=1.8f;
        int bearing=std::cos(6.2831853f*p.stride)>0 ? 1 : 0;
        speed=crawling ? limits.crawlSpeed() : speed*limits.pace(bearing);
        if(!limits.stand() && p.eye>.46f) speed=0;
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
        if ((k&jump) && !crawling && !(k&crouch) && p.grounded) { v.y=3.25f/(1.f+.006f*loadKg); p.grounded=false; }
        // A grounded cylinder can step onto a low tread, but must fit
        // both above the old footprint and at the new position.
        constexpr float step=.22f;
        Vec previousFeet=p.feet;
        float start=p.feet.y;
        bool onSolid=start>terrain.ground(p.feet.x,p.feet.z);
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
                if(q.y>=b.hi.y || q.y+body<=b.lo.y || !overlaps(q,b)) return false;
                // A falling body can expand over a stationary player. Permit
                // escape along either axis without allowing deeper penetration.
                if(!overlaps(p.feet,b)) return true;
                Vec centre=(b.lo+b.hi)*.5f;
                return axis ? std::abs(q.z-centre.z)<std::abs(p.feet.z-centre.z)
                            : std::abs(q.x-centre.x)<std::abs(p.feet.x-centre.x);
            });
            if (!occupied && clear(q,body) && (q.y<=p.feet.y || clear(raised,body))) p.feet=q;
            else velocity=0;
        }
        if (p.grounded && (onSolid || p.feet.y>terrain.ground(p.feet.x,p.feet.z)))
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
            if(!crawling) cycle*=.65f+.35f*limits.support();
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
