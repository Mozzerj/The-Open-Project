// physiology.hpp uses this file to trace wound paths through joint-local volumes.
// It uses animation.hpp to solve a shared skeleton for world and first-person poses.
#pragma once
#include "animation.hpp"
#include <functional>
#include <vector>

namespace top::range::infantry {
// The same local boxes drive interaction, projectile broad phase and wound sites.
// Signs follow the rig's lateral axis, independent of the camera.
enum class Part { head,neck,chest,pelvis,upperArm,forearm,hand,thigh,shin,foot,helmet,vest,pack,weapon };
struct Section {
    Part part;
    Region region;
    int side;
    std::reference_wrapper<const Frame> joint;
    Vec centre,radius;
    float resistance{};
    Vec local(Vec v) const { return {dot(v,joint.get().x),dot(v,joint.get().y),dot(v,joint.get().z)}; }
    Box bounds() const { return {centre-radius,centre+radius}; }
};

template<class Visit>
void anatomy(const Pose& p,Visit visit) {
    auto section=[&](Part part,Region region,int side,const Frame& joint) {
        const auto& box=person().hit[int(part)];
        visit(Section{part,region,side,joint,box.centre,box.radius});
    };
    section(Part::head,Region::head,0,p.head);
    section(Part::neck,Region::head,0,p.chest);
    section(Part::chest,Region::torso,0,p.chest);
    section(Part::pelvis,Region::torso,0,p.pelvis);
    for(int i:{0,1}) {
        int side=i?1:-1;
        section(Part::upperArm,Region::arm,side,p.sleeve[i]);
        section(Part::forearm,Region::arm,side,p.forearm[i]);
        section(Part::hand,Region::arm,side,p.hand[i]);
        section(Part::thigh,Region::leg,side,p.thigh[i]);
        section(Part::shin,Region::leg,side,p.shin[i]);
        section(Part::foot,Region::leg,side,p.boot[i]);
    }
}

enum Structure : unsigned {
    bone=1,brain=2,spine=4,heart=8,leftLung=16,rightLung=32,liver=64,spleen=128,
    kidney=256,abdomen=512,vessel=1024,nerve=2048
};
struct Wound {
    Part part{};
    int side{};
    Vec entry{},end{}; // Joint-local path, stable after the hit reaction.
    unsigned structures{};
    float severity{},loss{};
    std::int64_t tick{};
    bool dressed{},compressed{},splinted{},sealed{},constricted{};
    bool operator==(const Wound&) const = default;
    bool has(unsigned mask) const { return (structures&mask)!=0; }
};

// Fictional rig volumes and relative game coefficients, not clinical parameters.
// Only the traversed portion of the section can affect internal structures.
inline unsigned structures(Part part,int side,Vec start,Vec delta) {
    unsigned mask=0;
    auto test=[&](unsigned flags,Vec centre,Vec radii) {
        if(boxEntry({centre-radii,centre+radii},start,delta,1)>=0) mask|=flags;
    };
    switch(part) {
    case Part::head:
        test(bone,{0,.018f,0},{.105f,.119f,.118f});
        test(brain,{0,.044f,-.02f},{.082f,.078f,.086f});
        break;
    case Part::neck:
        test(spine|bone,{0,.504f,-.039f},{.023f,.045f,.023f});
        for(float x:{-.04f,.04f}) test(vessel,{x,.504f,.01f},{.01f,.045f,.012f});
        break;
    case Part::chest:
        test(spine|bone,{0,.22f,-.113f},{.023f,.26f,.022f});
        test(heart,{.023f,.285f,.043f},{.044f,.055f,.052f});
        test(vessel,{0,.22f,-.067f},{.014f,.23f,.014f});
        test(liver,{-.084f,.147f,.032f},{.081f,.047f,.069f});
        test(spleen,{.129f,.152f,-.008f},{.031f,.042f,.05f});
        test(abdomen,{0,.035f,.018f},{.149f,.073f,.097f});
        for(float x:{-.11f,.11f}) {
            test(x>0 ? leftLung : rightLung,{x,.333f,0},{.067f,.117f,.102f});
            test(kidney,{x,.107f,-.095f},{.031f,.045f,.029f});
        }
        break;
    case Part::pelvis:
        test(bone,{0,-.025f,-.05f},{.166f,.06f,.064f});
        test(abdomen,{0,.071f,.04f},{.13f,.056f,.063f});
        break;
    case Part::upperArm: case Part::forearm: case Part::thigh: case Part::shin: {
        float radius=(part==Part::thigh || part==Part::shin) ? .028f : .018f;
        test(bone,{0,-.2f,0},{radius,.26f,radius});
        test(vessel,{-side*.043f,-.2f,.012f},{.009f,.26f,.011f});
        test(nerve,{side*.032f,-.2f,-.025f},{.009f,.26f,.009f});
        break;
    }
    case Part::hand: case Part::foot:
        test(bone,{},{.039f,.04f,.075f});
        break;
    default: break;
    }
    return mask;
}

// Sort only intersected sections. The incoming path starts at the first
// surface, and stops at scenery or exhausted penetration.
struct WoundPath {
    struct Span { Section section; float begin,end; };
    std::vector<Span> spans;
    Vec origin,dir;
    float limit;
    WoundPath(Vec point,Vec direction,float distance) : origin(point),dir(direction),limit(distance) {}
    void include(Section s) {
        auto start=s.local(origin-s.joint.get().o),ray=s.local(dir);
        float enter=boxEntry(s.bounds(),start,ray,limit);
        if(enter<0) return;
        float reverse=boxEntry(s.bounds(),start+ray*limit,ray*(-1),limit);
        if(reverse>=0 && limit-reverse>enter+.00001f) spans.push_back({s,enter,limit-reverse});
    }
    template<class Add>
    void resolve(float energy,std::int64_t tick,Add add) {
        std::stable_sort(spans.begin(),spans.end(),[](const Span& a,const Span& b){return a.begin<b.begin;});
        for(const auto& [s,begin,end]:spans) {
            if(energy<=0) break;
            if(s.region==Region::gear) { energy-=s.resistance; continue; }
            float depth=std::min(end-begin,energy*.62f);
            Vec entry=s.local(origin+dir*begin-s.joint.get().o),delta=s.local(dir)*depth;
            auto mask=structures(s.part,s.side,entry,delta);
            float severity=saturate(energy)*saturate(depth/.085f);
            float loss=severity*(.001f+depth*.006f);
            if(mask&vessel) loss+=severity*.014f;
            if(mask&(liver|spleen|kidney|heart)) loss+=severity*.007f;
            add(Wound{s.part,s.side,entry,entry+delta,mask,severity,loss*person().bloodLoss,tick});
            energy-=depth/.62f+((mask&bone) ? .19f : 0.f);
        }
    }
};
} // namespace top::range::infantry
