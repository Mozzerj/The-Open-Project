#pragma once
#include "animation.hpp"
#include "sight.hpp"

namespace top::range::infantry {
enum class Region { none,head,torso,arm,leg,gear };
struct Kit {
    bool helmet=true,carrier=true,carbine=true;
    int spareMagazines=3;
    bool operator==(const Kit&) const = default;
};
struct Contact {
    float distance=-1;
    int index=-1;
    Region region=Region::none;
};

// The route is still scripted. Each soldier owns its progress, equipment
// and contact history. Derive the same pose on headless and visual hosts.
struct Soldier {
    int id;
    Kit kit{};
    int phase{};
    int contacts{};
    Region last{};
    int reaction{};
    bool waiting{};
    bool operator==(const Soldier&) const = default;
    Pose pose() const {
        float t=1-reaction/45.f;
        float flinch=ease(t/.16f)*(1-ease((t-.16f)/.84f));
        return animate(id-1,phase,flinch);
    }
    Vec feet() const { return anchor(id-1,phase); }
    Box hull() const {
        Vec at=feet();
        return {at-Vec{.31f,0,.31f},at+Vec{.31f,1.86f,.31f}};
    }
    void record(Region part) {
        ++contacts;
        last=part;
        reaction=45;
    }
    // Trace in each joint's local frame. A gap between limbs stays open.
    void trace(int index,Vec origin,Vec dir,float minimum,float& limit,Contact& result) const {
        auto p=pose();
        auto test=[&](Region part,const Frame& joint,Vec centre,Vec radius) {
            auto local=[&](Vec v){ return Vec{dot(v,joint.x),dot(v,joint.y),dot(v,joint.z)}; };
            float t=boxEntry({centre-radius,centre+radius},local(origin-joint.o),local(dir),limit,minimum);
            if(t>=0 && (result.index<0 || t<limit)) {
                result={t,index,part};
                limit=t;
            }
        };
        test(Region::head,p.head,{0,0,.01f},{.12f,.148f,.137f});
        if(kit.helmet) test(Region::gear,p.head,{0,.11f,0},{.145f,.075f,.16f});
        test(Region::torso,p.chest,{0,.22f,0},{.202f,.26f,.158f});
        test(Region::torso,p.pelvis,{},{.19f,.13f,.132f});
        test(Region::gear,p.chest,{0,.28f,-.224f},{.155f,.18f,.078f});
        if(kit.carrier) test(Region::gear,p.chest,{0,.19f,.19f},{.14f,.09f,.04f});
        if(kit.carbine) test(Region::gear,p.weapon,{0,-.093f,.32f},{.038f,.045f,.30f});
        if(kit.carbine) test(Region::gear,p.weapon,{0,-.20f,.35f},{.025f,.068f,.041f});
        for(int i:{0,1}) {
            test(Region::arm,p.sleeve[i],{0,-.16f,0},{.082f,.19f,.085f});
            test(Region::arm,p.forearm[i],{0,-.17f,0},{.061f,.18f,.066f});
            test(Region::arm,p.hand[i],{},{.054f,.057f,.064f});
            test(Region::leg,p.thigh[i],{0,-.21f,0},{.096f,.24f,.104f});
            test(Region::leg,p.shin[i],{0,-.21f,0},{.077f,.22f,.083f});
            test(Region::leg,p.boot[i],{0,-.02f,.04f},{.073f,.085f,.137f});
        }
    }
};

struct Depot {
    std::array<Soldier,2> units{{{1},{2}}};
    bool active=true,frozen=false,pending=false;
    bool operator==(const Depot&) const = default;

    Contact trace(Vec eye,Vec dir,float limit,float minimum=0) const {
        Contact result;
        if(active) for(int i:{0,1}) units[i].trace(i,eye,dir,minimum,limit,result);
        return result;
    }
    Contact visible(const Sight& scene,const Player& p,float limit) const {
        Contact result=trace(p.camera(),p.look(),limit,.08f);
        if(result.index>=0 && scene.trace(p.camera(),p.look(),result.distance,.08f)>=0) return {};
        return result;
    }
    static bool overlaps(const Soldier& unit,const Player& p) {
        auto b=unit.hull();
        return (p.feet.y<b.hi.y && p.feet.y+p.eye+.14f>b.lo.y && World::overlaps(p.feet,b))
            || World::overlaps(p.camera(),b);
    }
    bool tick(const World& world,Player& p,Input in) {
        if(in.keys&~validKeys) return false;
        if(in.keys&reset) {
            *this=Depot{};
            return world.tick(p,in);
        }
        if(in.toggleFreeze) frozen=!frozen;
        if(in.toggleInfantry) {
            pending=!active && !pending;
            active=false;
        }
        // Never put a solid soldier on top of the player when restoring.
        if(pending && !overlaps(units[0],p) && !overlaps(units[1],p)) {
            active=true;
            pending=false;
        }
        if(!active) return world.tick(p,in);
        std::array<Box,2> bodies{units[0].hull(),units[1].hull()};
        if(!world.tick(p,in,bodies)) return false;
        if(!frozen) for(int i:{0,1}) {
            auto& u=units[i];
            if(u.reaction) --u.reaction;
            Soldier next=u;
            next.phase=(u.phase+1)%1600;
            auto blocked=[&](const Soldier& candidate) {
                return overlaps(candidate,p) || !world.clear(candidate.feet(),1.86f)
                    || World::overlaps(candidate.feet(),units[1].hull());
            };
            u.waiting=i==0 && blocked(next);
            // Anticipate an occupied landing before lifting the next boot.
            // Still test every tick if the player cuts in partway through.
            if(i==0 && u.phase%50==0 && !u.waiting) {
                Soldier landing=u;
                landing.phase=(u.phase+50)%1600;
                u.waiting=blocked(landing);
            }
            if(!u.waiting) u.phase=next.phase;
        }
        return true;
    }
};
} // namespace top::range::infantry
