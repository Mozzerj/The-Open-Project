// object_physics.hpp uses this file to decide which physical interactions are in reach.
// It uses queries.hpp to compare terrain, body, vehicle and object intersections.
#pragma once
#include "queries.hpp"

namespace top::range {
constexpr int objectBase=10000;
inline float objectMass(const PhysicalObject& o,const Inventory& kit) {
    float mass=o.kg;
    if(o.has(storage)) for(int i=0;i<kit.count();++i) {
        auto s=kit.where(i);
        if(kit.parent(s).host==o.host && !(kit.owner(s)>=0 && kit.kind(s.host)==Item::aid))
            mass+=kit.grams(i)*.001f;
    }
    return mass;
}
inline int gripCount(const PhysicalObject& o,float mass) {
    return o.has(twoHands) || (!o.has(hinged) && mass>5) ? 2 : 1;
}
inline float liftLimit(const CharacterMotion& m,int hands) {
    auto& p=m.physical;
    float strength=hands==2 ? std::min(p.arm[0],p.arm[1]) : std::max(p.arm[0],p.arm[1]);
    return p.energy()*strength*(hands==2 ? 26.f : 6.f);
}
inline Options objectOptions(ObjectView objects,const Inventory& kit,const CharacterMotion& m,int id) {
    Options out;
    if(m.gripping()) id=m.grasp.id;
    if(id<0 || id>=int(objects.size()) || !m.physical.hands() || !m.grounded ||
       m.stumble || m.crossing.active() || m.pulling()) return out;
    auto& o=objects[id];
    out.target.host=objectBase+id;
    if(m.gripping()) {
        if(m.grasp.action==Action::carry) {
            out.add(Action::place);
            if(o.has(droppable)) out.add(Action::drop);
            if(o.has(throwable)) out.add(Action::toss);
        } else out.add(Action::release);
        return out;
    }
    if(o.owner || o.secured) return out;
    if(o.has(hinged)) {
        out.add(o.locked ? Action::locked : o.yaw>.05f ? Action::close : Action::open);
    } else if(o.has(movable)) {
        float mass=objectMass(o,kit);
        int hands=gripCount(o,mass);
        if(m.physical.hands()>=hands) {
            bool stacked=std::any_of(objects.begin(),objects.end(),[&](auto& item) {
                return item.sleeping && item.support==id;
            });
            if(!stacked && mass<=liftLimit(m,hands)) {
                if(o.has(graspable)) out.add(Action::grab);
                if(o.has(portable)) out.add(Action::carry);
            }
            if((o.has(pushable) || o.has(pullable)) && mass*o.friction<=liftLimit(m,hands)*1.6f)
                out.add(Action::drag);
        }
    }
    return out;
}

// Called once for each controller before its locomotion step. A grip owns a
// constraint, never the object's transform. Only the solver moves objects.
struct Manipulation {
    Objects& objects;
    const Inventory& kit;
    const Queries& queries;
    std::vector<int> participants{};
    bool reachable(const CharacterMotion& m,int host,int id,Vec point) const {
        Vec delta=point-m.camera();
        float distance=infantry::length(delta);
        if(distance<.001f || distance>2.15f) return false;
        Vec dir=delta*(1/distance);
        float limit=distance-.008f;
        if(queries.geometry.trace(m.camera(),dir,limit)>=0) return false;
        for(int i=0;i<int(objects.size());++i)
            if(i!=id && objects[i].trace(m.camera(),dir,limit)>=0) return false;
        infantry::Contact hit;
        for(auto& body:queries.actors.bodies) if(body.host!=host) body.trace(m.camera(),dir,0,limit,hit);
        return !hit;
    }
    void control(CharacterMotion& m,int host,Input& in,bool busy=false) {
        auto& g=m.grasp;
        auto use=in.use;
        bool request=use.action>=Action::open && use.action<Action::dragPerson;
        if(request) in.use={};
        if(!m.gripping()) {
            if(busy || !request || use.action==Action::locked) return;
            int id=queries.trace(m.camera(),m.gaze(),2.15f,0,host).object;
            auto options=objectOptions(objects,kit,m,id);
            if(options.target!=use.target || options.index(use.action)<0) return;
            auto& o=objects[id];
            if(use.revision!=o.revision) return;
            float side=o.local(m.camera()).z>=0 ? 1.f : -1.f;
            if(o.has(hinged) && !reachable(m,host,id,o.handle(side))) return;
            g.id=id;
            g.side=side;
            g.action=use.action;
            g.yaw=o.yaw+m.yaw;
            o.owner=host;
            o.support=-1;
            o.lowering=false;
            o.latched=o.driving=o.sleeping=false;
            ++o.revision;
            request=false;
        }
        auto& o=objects[g.id];
        float mass=objectMass(o,kit);
        bool drag=g.action==Action::drag;
        g.hands=gripCount(o,mass);
        g.load=o.has(hinged) ? 0 : drag ? mass*.45f : mass;
        auto release=[&] {
            if(o.owner==host) { o.lowering=false; o.owner=0; ++o.revision; }
            g={};
        };
        Vec point=o.has(hinged) ? o.handle(g.side) : o.center;
        if((drag && mass*o.friction>liftLimit(m,g.hands)*1.6f) || o.owner!=host || busy || in.cancelWork || !m.grounded || m.stumble || m.crossing.active() ||
           m.physical.hands()<g.hands || (!drag && !o.has(hinged) && mass>liftLimit(m,g.hands)) ||
           !reachable(m,host,g.id,point)) { release(); return; }
        participants.push_back(host);
        bool rotate=in.observing;
        in.fire=in.reload=in.selectRifle=in.selectOptics=in.observing=in.traverse=false;
        in.keys&=~(jump|sprint);
        m.observing=false;
        if(request && use.target.host==objectBase+g.id && use.revision==o.revision &&
           objectOptions(objects,kit,m,g.id).index(use.action)>=0) {
            if(use.action==Action::toss)
                o.velocity=m.velocity+m.look()*(8.f*m.physical.energy()/std::sqrt(mass))+Vec{0,1.4f,0};
            if(use.action==Action::place) {
                // Lower under control until contact, still subject to reach and injury.
                g.action=Action::place;
                o.lowering=true;
                o.velocity={};
                o.spin=0;
                return;
            }
            release();
            return;
        }
        ++g.ticks;
        if(o.has(hinged)) {
            if(!in.spaceHeld) {
                if(g.ticks<=18) {
                    o.target=g.action==Action::open ? o.high : o.low;
                    o.driving=true;
                }
                release();
                return;
            }
            if(g.ticks>=18 || in.fine) {
                g.ticks=std::max(19,g.ticks);
                float speed=(-in.my*g.side*.45f+in.mx*.14f+in.fine*.018f);
                o.spin=std::clamp(speed,-3.5f,3.5f);
            }
            in.mx=in.my=0;
            g.point[0]=g.point[1]=point;
        } else {
            if(g.action==Action::grab && o.has(portable) && !in.spaceHeld && g.ticks<=18)
                g.action=Action::carry;
            if(g.action==Action::place) {
                if(o.sleeping) { release(); return; }
                o.velocity={0,-1.6f,0};
            } else if(g.action!=Action::carry && !in.spaceHeld) { release(); return; }
            if(g.action!=Action::place) steer(m,o,in,rotate,drag,mass);
            for(int i=0;i<2;++i) {
                float side=i ? -1.f : 1.f;
                g.point[i]=o.frame().point({side*o.half.x,0,g.side*o.half.z*.48f});
            }
        }
    }
    static void steer(CharacterMotion& m,PhysicalObject& o,Input& in,bool rotate,bool drag,float mass) {
        auto& g=m.grasp;
        if(rotate) { g.yaw-=in.mx*.007f; in.mx=in.my=0; }
        o.spin=std::clamp(std::remainder(g.yaw-m.yaw-o.yaw,6.2831853f)*14.f,-4.f,4.f);
        Vec goal=m.camera()+m.ahead()*(.55f+o.half.z)+Vec{0,-.36f+m.look().y*.94f,0};
        if(drag) {
            goal.y=o.center.y;
            float along=infantry::dot(goal-o.center,m.ahead());
            if((along>0 && !o.has(pushable)) || (along<0 && !o.has(pullable))) goal=o.center;
        }
        float limit=drag ? 2.2f : 5.f;
        Vec v=(goal-o.center)*12.f;
        v=v*(limit/std::max(limit,infantry::length(v)));
        o.velocity=infantry::blend(o.velocity,v,std::clamp(3.f/mass,.09f,.48f));
        if(drag) o.velocity.y=-.12f;
    }
};
} // namespace top::range
