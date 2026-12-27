// actors.hpp uses this file to advance a fallen body and reconstruct its joint pose.
// It uses animation.hpp to solve a shared skeleton for world and first-person poses.
#pragma once
#include "animation.hpp"
#include "world.hpp"

namespace top::range::infantry {
// Range fall rig. Integrate the trunk and four end effectors only while
// control is lost. The same two-link solvers rebuild knees and elbows.
struct Collapse {
    enum Node { hip,shoulder,leftFoot,rightFoot,leftHand,rightHand,count };
    std::array<Vec,count> points{},previous{};
    Vec lateral{},towardsFeet{};
    int age{},rising{};
    float ground{};
    bool settled{};
    bool operator==(const Collapse&) const = default;
    bool active() const { return age!=0; }
    void start(const Pose& p,Vec incident) {
        age=1;
        lateral=p.pelvis.x;
        points={p.pelvis.o,p.chest.point({0,.443f,0}),p.boot[0].o,p.boot[1].o,p.hand[0].o,p.hand[1].o};
        previous=points;
        // Knees yield and the trunk tips into the fall. Use a small bias
        // when fainting from a perfectly balanced stance.
        float sign=dot(incident,p.pelvis.z)>.25f ? 1.f : -1.f;
        towardsFeet=p.pelvis.z*(-sign);
        previous[shoulder]=points[shoulder]-p.pelvis.z*(sign*.008f);
        previous[hip]=points[hip]-p.pelvis.z*(sign*.003f);
        for(int i:{0,1}) previous[leftHand+i]=points[leftHand+i]-lateral*(i ? .007f : -.007f);
    }
    static void floorContact(Vec& p,Vec& old,const World& world,float radius) {
        float floor=world.terrain.ground(p.x,p.z)+radius;
        if(p.y<floor) {
            p.y=floor;
            old=blend(old,p,.32f);
            old.y=p.y;
        }
        for(auto& o:world.dynamic) {
            Vec local=o.local(p),h=o.half;
            Vec nearest=o.frame().point({std::clamp(local.x,-h.x,h.x),std::clamp(local.y,-h.y,h.y),
                                         std::clamp(local.z,-h.z,h.z)});
            Vec d=p-nearest;
            if(dot(d,d)<radius*radius && dot(d,d)>1e-10f) p=nearest+unit(d)*radius;
        }
        for(auto& b:world.solids) {
            Vec nearest{std::clamp(p.x,b.lo.x,b.hi.x),std::clamp(p.y,b.lo.y,b.hi.y),std::clamp(p.z,b.lo.z,b.hi.z)};
            Vec d=p-nearest;
            if(dot(d,d)<radius*radius && dot(d,d)>1e-10f) p=nearest+unit(d)*radius;
        }
    }
    void constrain(int a,int b,Vec offset,float reach,bool rigid=false) {
        Vec diff=points[b]-(points[a]+offset);
        float d=length(diff);
        if(d<.00001f || (!rigid && d<=reach)) return;
        Vec correction=diff*((d-reach)/d);
        float weight=rigid ? .5f : .14f;
        points[a]=points[a]+correction*weight;
        points[b]=points[b]-correction*(1-weight);
    }
    bool tick(const World& world,bool awake,bool packed) {
        if(awake && settled) {
            if(++rising>=110) *this={};
            return true;
        }
        if(rising) { rising=0; return true; }
        if(settled) return false;
        ++age;
        ground=world.terrain.ground(points[hip].x,points[hip].z);
        auto before=points;
        for(int i=0;i<count;++i) {
            points[i]=points[i]+(points[i]-previous[i])*.987f-Vec{0,.000981f,0};
            previous[i]=before[i];
        }
        for(int pass=0;pass<6;++pass) {
            constrain(hip,shoulder,{},.528f,true);
            for(int i:{0,1}) {
                Vec side=lateral*(i ? 1.f : -1.f);
                // Keep locked knees from folding back through the torso.
                float extend=ease((age-18)*.019f);
                float along=dot(points[leftFoot+i]-points[hip],towardsFeet);
                if(along<extend*.64f) points[leftFoot+i]=points[leftFoot+i]+towardsFeet*((extend*.64f-along)*.08f);
                constrain(hip,leftFoot+i,side*person().hipHalf,person().leg.reach());
                constrain(shoulder,leftHand+i,side*person().shoulderHalf,person().arm.reach());
            }
            for(int i=0;i<count;++i) {
                float r=i==hip ? .155f : i==shoulder ? (packed ? .28f : .18f) :
                        i<=rightFoot ? .105f : .07f;
                floorContact(points[i],previous[i],world,r);
            }
        }
        float movement=0;
        for(int i=0;i<count;++i) movement+=dot(points[i]-before[i],points[i]-before[i]);
        settled=age>85 && movement<.00000012f;
        return true;
    }
    // The hinge travels on a circle perpendicular to the root-to-tip
    // axis. Clamp its vertical projection on that circle, preserving both
    // link lengths even when the normal knee or elbow pole points down.
    Vec supported(Vec a,Vec& b,Vec pole,Human::Chain chain) const {
        auto circle=bendCircle(a,b,pole,chain);
        b=circle.tip;
        Vec axis=circle.axis,mid=circle.centre,bend=circle.direction,joint=circle.joint();
        float radius=circle.radius;
        float floor=ground+.068f;
        if(joint.y>=floor || radius<.00001f) return joint;
        Vec up=unit(Vec{0,1,0}-axis*axis.y);
        if(up.y<.00001f) return joint;
        float y=std::clamp((floor-mid.y)/(radius*up.y),-1.f,1.f);
        Vec side=cross(axis,up);
        if(dot(side,bend)<0) side=side*(-1);
        return mid+(up*y+side*std::sqrt(std::max(0.f,1-y*y)))*radius;
    }
    Pose pose(const Pose& upright) const {
        if(age==1) return upright;
        float t=ease(float(rising)/110);
        auto at=[&](int index,Vec goal){return blend(points[index],goal,t);};
        Vec base=at(hip,upright.pelvis.o),top=at(shoulder,upright.chest.point({0,.443f,0}));
        Frame root=limb(top,base,lateral);
        root.o=base;
        Pose p;
        p.pelvis=root;
        p.chest=root.at({0,.085f,0});
        p.head=p.chest.at({0,.64f,.032f}).pitch(-.12f);
        p.head.o.y=std::max(.16f,p.head.o.y-.12f*(1-t)*ease((age-35)*.033f));
        p.weapon=p.chest.at({-.24f,.34f,.22f}).turn(1.38f);
        auto align=[&](Frame& f,const Frame& goal) {
            f.o=blend(f.o,goal.o,t);
            f.y=unit(blend(f.y,goal.y,t));
            f.z=unit(cross(blend(f.x,goal.x,t),f.y));
            f.x=cross(f.y,f.z);
        };
        align(p.weapon,upright.weapon);
        align(p.head,upright.head);
        for(int i:{0,1}) {
            float side=i ? 1.f : -1.f;
            p.boot[i]=root;
            p.boot[i].o=points[leftFoot+i];
            align(p.boot[i],upright.boot[i]);
            p.hand[i]=root;
            p.hand[i].o=points[leftHand+i];
            align(p.hand[i],upright.hand[i]);
            Vec knee=root.z+root.x*(side*.22f);
            Vec elbow=root.x*side-root.y;
            if(knee.y<0) knee.y=-knee.y;
            Vec hipAt=p.pelvis.point({side*person().hipHalf,0,0});
            Vec shoulderAt=p.chest.point({side*person().shoulderHalf,.443f,0});
            Vec k=supported(hipAt,p.boot[i].o,knee,person().leg);
            Vec e=supported(shoulderAt,p.hand[i].o,elbow,person().arm);
            p.thigh[i]=limb(hipAt,k,root.x);
            p.shin[i]=limb(k,p.boot[i].o,root.x);
            p.sleeve[i]=limb(shoulderAt,e,root.x);
            p.forearm[i]=limb(e,p.hand[i].o,root.x);
        }
        return p;
    }
    Box hull(const Pose& p) const {
        Box b{p.head.o,p.head.o};
        for(Vec v:{p.pelvis.o,p.head.o,p.boot[0].o,p.boot[1].o,p.hand[0].o,p.hand[1].o}) {
            b.lo={std::min(b.lo.x,v.x),std::min(b.lo.y,v.y),std::min(b.lo.z,v.z)};
            b.hi={std::max(b.hi.x,v.x),std::max(b.hi.y,v.y),std::max(b.hi.z,v.z)};
        }
        Vec margin{.15f,.16f,.15f};
        return {b.lo-margin,b.hi+margin};
    }
};
} // namespace top::range::infantry
