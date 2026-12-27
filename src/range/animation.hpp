// anatomy.hpp and collapse.hpp use this file to solve a shared skeleton for world and first-person poses.
// It uses human.hpp to share body dimensions and medical tuning across characters.
#pragma once
#include "human.hpp"
#include "capabilities.hpp"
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
    bool operator==(const Frame&) const = default;
    Vec o{},x{1,0,0},y{0,1,0},z{0,0,1};
    Vec point(Vec p) const { return o+x*p.x+y*p.y+z*p.z; }
    Frame at(Vec p) const { return {point(p),x,y,z}; }
    Frame turn(float a) const {
        float s=std::sin(a),c=std::cos(a);
        return {o,x*c-z*s,y,z*c+x*s};
    }
    Frame tilt(float a) const {
        float s=std::sin(a),c=std::cos(a);
        return {o,x*c-y*s,y*c+x*s,z};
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
// Intersect the two reach spheres once. The pole selects a point on
// their circle. Collapse also uses this circle to keep joints above ground.
struct BendCircle {
    Vec axis,centre,direction,tip;
    float radius;
    Vec joint() const {return centre+direction*radius;}
};
inline BendCircle bendCircle(Vec a,Vec b,Vec pole,Human::Chain chain) {
    float distance=length(b-a);
    Vec axis=distance>1e-6f?(b-a)*(1.f/distance):Vec{0,-1,0};
    float reach=std::clamp(distance,std::abs(chain.upper-chain.lower),chain.reach());
    float along=reach>1e-6f ? .5f*(reach+(chain.upper*chain.upper-chain.lower*chain.lower)/reach) : 0.f;
    Vec radial=pole-axis*dot(pole,axis);
    if(dot(radial,radial)<1e-10f)
        radial=cross(axis,std::abs(axis.x)<.9f?Vec{1,0,0}:Vec{0,0,1});
    return {axis,a+axis*along,unit(radial),a+axis*reach,
            std::sqrt(std::max(0.f,chain.upper*chain.upper-along*along))};
}
struct Pose {
    bool operator==(const Pose&) const = default;
    Frame pelvis,chest,head,weapon;
    std::array<Frame,2> thigh,shin,boot,sleeve,forearm,hand;
};
// Both the first-person and world poses use the same skeleton and link lengths.
// Their target frames can be in camera space or world space.
inline void solveLeg(Pose& pose,int i,Vec hip,Vec pole,Vec axis) {
    Vec ankle=pose.boot[i].o;
    // The grip and sole are anchors. Shift the root only by the excess
    // beyond the reach envelope, including fully folded asymmetric limbs.
    auto arc=bendCircle(hip,ankle,pole,person().leg);
    Vec offset=ankle-arc.tip;
    hip=hip+offset;
    Vec knee=arc.joint()+offset;
    pose.thigh[i]=limb(hip,knee,axis);
    pose.shin[i]=limb(knee,ankle,axis);
}
inline void solveArm(Pose& pose,int i,Vec shoulder,Vec wrist,Vec pole,Vec axis) {
    auto arc=bendCircle(shoulder,wrist,pole,person().arm);
    Vec offset=wrist-arc.tip;
    shoulder=shoulder+offset;
    Vec elbow=arc.joint()+offset;
    pose.sleeve[i]=limb(shoulder,elbow,axis);
    pose.forearm[i]=limb(elbow,wrist,axis);
}

// Deflect the elbow or knee about the root-to-tip axis. This keeps the
// planted sole or grip and both segment lengths, even during recovery.
inline void fracturePose(Pose& p,const PhysicalCapabilities& limits,bool camera,float weight=1) {
    for(int i:{0,1}) {
        int side=camera ? 1-i : i;
        auto bend=[&](Frame& a,Frame& b,Frame& end,Fracture f,float length) {
            if(f==Fracture{}) return;
            float sign=(i ? 1.f : -1.f)*weight;
            Vec tip=b.point({0,-length,0}), axis=unit(tip-a.o);
            Vec link=b.o-a.o;
            float angle=sign*(.68f*f.proximal-.56f*f.distal);
            Vec mid=a.o+link*std::cos(angle)+cross(axis,link)*std::sin(angle)
                     +axis*(dot(axis,link)*(1-std::cos(angle)));
            a=limb(a.o,mid,a.x);
            b=limb(mid,tip,b.x);
            end=end.tilt(sign*.44f*f.tip);
        };
        bend(p.thigh[i],p.shin[i],p.boot[i],limits.legBend[side],person().leg.lower);
        bend(p.sleeve[i],p.forearm[i],p.hand[i],limits.armBend[side],person().arm.lower);
    }
}

enum class Region { none,head,torso,arm,leg,gear };
struct Response {
    Region region{};
    Vec direction{};  // Incident travel in the struck torso frame.
    float offset{},height{},strength{};
    int side{},remaining{};
    bool operator==(const Response&) const = default;
    float pulse(float delay,float peak) const {
        float age=(45-remaining)*.01f-delay;
        return strength*ease(age/peak)*(1-ease((age-peak)/(.45f-delay-peak)));
    }
};
struct Motion {
    Frame root;
    std::array<Frame,2> boots;
    float breathing{},bend{},raise{},twist{},bob{},lead{},gaze{};
};
inline Pose solvePose(const Motion& motion,const Response& reaction) {
    const auto& [root,boots,breathing,bend,raise,twist,bob,lead,gaze]=motion;
    Pose p;
    p.boot=boots;
    // Solve the contact against the underlying stance before IK. The
    // shoulders lag a blow to a limb, while a leg yields under the hip.
    const auto& r=reaction;
    bool leg=r.region==Region::leg,arm=r.region==Region::arm;
    float side=r.side ? float(r.side) : r.offset;
    float local=r.pulse(0,leg ? .115f : .055f);
    float trunk=r.pulse(arm || leg ? .04f : .012f,.085f);
    float weight=trunk*(leg ? .26f : arm ? .52f : r.region==Region::gear ? .60f : 1.f);
    float drop=leg ? .117f*local : .032f*weight;
    float torque=(r.direction.x*.26f-side*r.direction.z*.39f)*weight;
    float pitch=r.direction.z*(.19f+.08f*r.height)-r.direction.y*.15f;
    float tilt=r.direction.x*.25f-side*.07f;
    p.pelvis=root.at({-side*drop*.43f,.90f+bob-.29f*bend-drop,-.145f*bend}).turn(twist);
    p.chest=p.pelvis.at({0,.085f+.006f*breathing,0}).turn(-1.65f*twist+.28f*lead+torque)
        .pitch(.085f+.34f*bend+pitch*weight).tilt(tilt*weight-(leg ? side*.17f*local : 0));
    float neck=r.region==Region::head ? local : .24f*r.pulse(.045f,.095f);
    p.head=p.chest.at({0,.64f,.032f}).pitch(-.07f-.31f*bend+neck*(pitch+.09f))
        .turn(lead+gaze+neck*(r.direction.x*.28f-side*.22f))
        .tilt(neck*tilt);
    float deflect=arm ? local : (r.region==Region::gear ? .58f*local : .18f*trunk);
    p.weapon=p.chest.at({-.14f+.045f*raise,.335f+.177f*raise-.069f*deflect,.105f})
        .turn(.84f*(1-raise)-side*.14f*deflect).pitch(.39f*(1-raise)-.31f*bend+.255f*deflect);
    for(int i:{0,1}) {
        float sign=i ? 1.f : -1.f;
        Vec hip=p.pelvis.point({sign*person().hipHalf,0,0});
        float affected=sign==side ? local : 0;
        float buckle=leg ? affected*(sign*.57f+r.direction.x*.42f) : 0;
        solveLeg(p,i,hip,root.z+root.x*(sign*(.13f+.24f*bend)+buckle),root.x);
        Vec shoulder=p.chest.point({sign*person().shoulderHalf,.443f,0});
        p.hand[i]=p.weapon.at(i ? Vec{.024f,-.099f,.456f} : Vec{-.012f,-.145f,.204f});
        Vec wrist=p.hand[i].o;
        float pull=arm ? affected : 0;
        Vec pole=root.x*(sign*.72f+pull*(sign*.7f+r.direction.x*.41f))-root.y
                +root.z*(pull*r.direction.z-.3f);
        solveArm(p,i,shoulder,wrist,pole,root.x);
    }
    return p;
}
} // namespace top::range::infantry
