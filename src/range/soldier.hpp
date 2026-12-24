#pragma once
#include "ridge_motion.hpp"
#include "world.hpp"
#include "../entities.hpp"

namespace top::range::infantry {
struct Kit {
    // Derived slot references only. Inventory owns every item and round.
    int rifle=-1,shirt=-1,vest=-1,bag=-1,eyes=-1,radio=-1,head=-1;
    bool seated{};
    static Kit read(const Inventory& stock,int host) {
        auto item=[&](Store::Slot slot){return stock.first({slot,host});};
        return {item(Store::primary),item(Store::jacket),item(Store::carrier),item(Store::ruck),
                item(Store::eyes),item(Store::radio),item(Store::head),stock.seated(item(Store::primary))>=0};
    }
    bool operator==(const Kit&) const = default;
};
struct Contact {
    float distance=-1;
    Handle target{};
    explicit operator bool() const { return distance>=0; }
    Region region=Region::none;
    int side{};
};

// The route is still scripted. Each soldier owns its progress, equipment references
// and contact history. Derive the same pose on headless and visual hosts.
struct Soldier {
    Role role{};
    Kit kit{};
    int host{};
    Subject subject=Subject::hostile;
    int phase{};
    int contacts{};
    Response reaction{};
    bool waiting{};
    bool operator==(const Soldier&) const = default;
    // Stationary range placement, independent of hit reactions and health.
    Pose pose() const {
        if(role!=Role::casualty) return animate(role,phase,reaction);
        Pose p{};
        Frame root{feet()};
        p.pelvis=root.at({0,.16f,0}).pitch(-pi*.5f);
        p.chest=p.pelvis.at({0,.08f,kit.bag>=0 ? .14f : .012f});
        p.head=p.chest.at({0,.64f,kit.bag>=0 ? -.10f : .015f}).turn(.42f);
        p.weapon=p.chest.at({-.25f,.345f,kit.vest>=0 ? .27f : .19f}).turn(1.57f);
        for(int i:{0,1}) {
            float side=i ? 1.f : -1.f;
            p.boot[i]=root.at({side*.20f,.106f,.87f}).pitch(-1.35f).turn(side*.52f);
            solveLeg(p,i,p.pelvis.point({side*.105f,0,0}),root.y+root.x*(side*.2f),root.x);
            p.hand[i]=root.at({side*.46f,.075f,i ? -.026f : .068f}).pitch(-1.57f);
            solveArm(p,i,p.chest.point({side*.202f,.443f,0}),p.hand[i].o,root.x*side-root.y,root.x);
        }
        return p;
    }
    Vec feet() const { return anchor(role,phase); }
    Box hull() const {
        Vec at=feet();
        if(role==Role::casualty) return {at-Vec{.48f,0,.9f},at+Vec{.48f,.55f,.99f}};
        return {at-Vec{.31f,0,.31f},at+Vec{.31f,1.86f,.31f}};
    }
    void record(Contact hit,Vec point,Vec velocity,const Frame& chest) {
        Vec v=unit(velocity),d=point-chest.o;
        float force=saturate(length(velocity)/420.f);
        ++contacts;
        reaction={hit.region,{dot(v,chest.x),dot(v,chest.y),dot(v,chest.z)},
                  std::clamp(dot(d,chest.x)/.205f,-1.f,1.f),
                  std::clamp(dot(d,chest.y)/.6f,-1.f,1.f),force,hit.side,45};
    }
};

// Published only after the pose barrier. Queries and skinning share these frames.
struct Body {
    Handle handle;
    Role role;
    Kit kit;
    Pose joints;
    Box hull;
    int host{};
    Subject subject{};
    // Trace in each joint's local frame. A gap between limbs stays open.
    void trace(Vec origin,Vec dir,float minimum,float& limit,Contact& result) const {
        const auto& p=joints;
        int side=0;
        auto test=[&](Region part,const Frame& joint,Vec centre,Vec radius) {
            auto local=[&](Vec v){ return Vec{dot(v,joint.x),dot(v,joint.y),dot(v,joint.z)}; };
            float t=boxEntry({centre-radius,centre+radius},local(origin-joint.o),local(dir),limit,minimum);
            if(t>=0 && (!result || t<limit)) {
                result={t,handle,part,side};
                limit=t;
            }
        };
        test(Region::head,p.head,{0,0,.01f},{.12f,.148f,.137f});
        if(kit.head>=0) test(Region::gear,p.head,{0,.11f,0},{.145f,.075f,.16f});
        test(Region::torso,p.chest,{0,.22f,0},{.202f,.26f,.158f});
        test(Region::torso,p.pelvis,{},{.19f,.13f,.132f});
        if(kit.bag>=0) test(Region::gear,p.chest,{0,.28f,-.224f},{.155f,.18f,.078f});
        if(kit.vest>=0) test(Region::gear,p.chest,{0,.19f,.19f},{.14f,.09f,.04f});
        if(kit.rifle>=0) test(Region::gear,p.weapon,{0,-.093f,.32f},{.038f,.045f,.30f});
        if(kit.seated) test(Region::gear,p.weapon,{0,-.20f,.35f},{.025f,.068f,.041f});
        for(int i:{0,1}) {
            side=i ? 1 : -1;
            test(Region::arm,p.sleeve[i],{0,-.16f,0},{.082f,.19f,.085f});
            test(Region::arm,p.forearm[i],{0,-.17f,0},{.061f,.18f,.066f});
            test(Region::arm,p.hand[i],{},{.054f,.057f,.064f});
            test(Region::leg,p.thigh[i],{0,-.21f,0},{.096f,.24f,.104f});
            test(Region::leg,p.shin[i],{0,-.21f,0},{.077f,.22f,.083f});
            test(Region::leg,p.boot[i],{0,-.02f,.04f},{.073f,.085f,.137f});
        }
    }
};

struct BodyView {
    std::span<const Body> bodies;
    std::uint64_t world{},revision{};
    Contact trace(Vec origin,Vec dir,float limit,float minimum=0) const {
        Contact result;
        for(const Body& body:bodies) body.trace(origin,dir,minimum,limit,result);
        return result;
    }
};
} // namespace top::range::infantry
