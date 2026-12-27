// actors.hpp and queries.hpp use this file to combine character movement, worn equipment and anatomical contacts.
// It uses ridge_motion.hpp to sample the training patrol route and guard pose.
#pragma once
#include "ridge_motion.hpp"
#include "physiology.hpp"
#include "world.hpp"
#include "../entities.hpp"

namespace top::range::infantry {
struct Kit {
    // Derived slot references only. Inventory owns every item and round.
    int rifle=-1,shirt=-1,vest=-1,bag=-1,eyes=-1,radio=-1,head=-1;
    bool seated{};
    float helmetResistance=.26f,packResistance=.04f,vestResistance=.37f,weaponResistance=.52f;
    int trousers=-1,gloves=-1,boots=-1,facewear=-1;
    static Kit read(const Inventory& stock,int host) {
        // Resolve all root slots in one pass. The magazine belongs to the rifle.
        int slots[Store::facewear+1]{};
        for(int i=0;i<stock.count();++i) {
            auto at=stock.where(i);
            if(at.host==host && loadout.accepts(at.slot)) slots[at.slot]=i+1;
        }
        auto item=[&](Store::Slot slot){return slots[slot]-1;};
        auto protection=[&](Store::Slot s,float fallback) {
            int i=item(s);
            return i>=0 && stock.info(i).resistance>=0?stock.info(i).resistance:fallback;
        };
        return {item(Store::primary),item(Store::jacket),item(Store::carrier),item(Store::ruck),
                item(Store::eyes),item(Store::radio),item(Store::head),stock.seated(item(Store::primary))>=0,
                protection(Store::head,.26f),protection(Store::ruck,.04f),
                protection(Store::carrier,.37f),protection(Store::primary,.52f),
                item(Store::trousers),item(Store::gloves),item(Store::boots),item(Store::facewear)};
    }
    bool operator==(const Kit&) const = default;
};
struct Contact {
    float distance=-1;
    Handle target{};
    explicit operator bool() const { return distance>=0; }
    Region region=Region::none;
    int side{};
    Part part{};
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
    std::optional<CharacterMotion> motion{};
    Path path=defaultPath(role);
    bool operator==(const Soldier&) const = default;
    // Stationary range placement, independent of hit reactions and health.
    Pose pose() const {
        if(role!=Role::casualty) return solvePose(sampleMotion(role,phase,path),reaction);
        Pose p{};
        Frame root=Frame{feet()}.turn(path.yaw);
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
    Vec feet() const { return motion ? motion->feet : anchor(role,phase,path); }
    Box hull() const {
        Vec at=feet();
        if(motion) return {at-Vec{.32f,0,.32f},at+Vec{.32f,motion->eye+.14f,.32f}};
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
    std::array<unsigned,7> applied{};
    template<class Visit>
    void sections(Visit visit) const {
        anatomy(joints,visit);
        const auto& p=joints;
        if(kit.head>=0) visit(Section{Part::helmet,Region::gear,0,p.head,{0,.11f,0},{.145f,.075f,.16f},kit.helmetResistance});
        if(kit.bag>=0) visit(Section{Part::pack,Region::gear,0,p.chest,{0,.28f,-.224f},{.155f,.18f,.078f},kit.packResistance});
        if(kit.vest>=0) visit(Section{Part::vest,Region::gear,0,p.chest,{0,.19f,.19f},{.14f,.09f,.04f},kit.vestResistance});
        if(kit.rifle>=0) visit(Section{Part::weapon,Region::gear,0,p.weapon,{0,-.093f,.32f},{.038f,.045f,.30f},kit.weaponResistance});
        if(kit.seated) visit(Section{Part::weapon,Region::gear,0,p.weapon,{0,-.20f,.35f},{.025f,.068f,.041f},.18f});
    }
    // Movement hulls exclude extended limbs and equipment. Enclose each
    // oriented part separately before rejecting any projectile or focus ray.
    Box envelope() const {
        auto p=joints.chest.o;
        Box box{p,p};
        sections([&](const infantry::Section& part){
            auto centre=part.joint.get().point(part.centre);
            float r=infantry::length(part.radius)+.001f;
            auto& a=box.lo; auto& b=box.hi;
            a={std::min(a.x,centre.x-r),std::min(a.y,centre.y-r),std::min(a.z,centre.z-r)};
            b={std::max(b.x,centre.x+r),std::max(b.y,centre.y+r),std::max(b.z,centre.z+r)};
        });
        return box;
    }
    void trace(Vec origin,Vec dir,float minimum,float& limit,Contact& result) const {
        sections([&](Section s) {
            float t=boxEntry(s.bounds(),s.local(origin-s.joint.get().o),s.local(dir),limit,minimum);
            if(t>=0 && (!result || t<limit)) {
                result={t,handle,s.region,s.side,s.part};
                limit=t;
            }
        });
    }
    void strike(Patient& patient,Vec point,Vec dir,float speed,std::int64_t tick,float limit) const {
        WoundPath path(point,dir,limit);
        sections([&](Section s){path.include(s);});
        float relative=speed/420.f;
        path.resolve(relative*relative,tick,[&](Wound w){patient.add(w);});
    }
};

struct BodyView {
    std::span<const Body> bodies;
    std::uint64_t world{},revision{};
    // A guest sees the primary body instead of tracing against itself.
    const Body* primary{};
    std::span<const Box> envelopes{},hulls{};
    template<class Test> bool anyHull(Test test) const {
        if(hulls.size()==bodies.size()) {
            for(size_t i=0;i<hulls.size();++i) if(test(hulls[i],i)) return true;
        } else {
            for(size_t i=0;i<bodies.size();++i) if(test(bodies[i].hull,i)) return true;
        }
        return false;
    }
    const Body& visible(const Body& body) const {
        return primary && primary->handle==body.handle ? *primary : body;
    }
    Contact trace(Vec origin,Vec dir,float limit,float minimum=0,int ignore=0) const {
        Contact result;
        for(size_t i=0;i<bodies.size();++i) {
            const auto& body=bodies[i];
            if(ignore && body.host==ignore) continue;
            // Guest substitution changes the pose, so never use the replaced bounds.
            if(envelopes.size()==bodies.size() && (!primary || primary->handle!=body.handle) &&
               boxEntry(envelopes[i],origin,dir,limit,minimum)<0) continue;
            visible(body).trace(origin,dir,minimum,limit,result);
        }
        return result;
    }
};
} // namespace top::range::infantry
