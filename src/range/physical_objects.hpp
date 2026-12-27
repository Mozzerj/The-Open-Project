// World queries and object physics share these boxes so reach, obstruction and contact agree.
// Vector maths transforms between local and world space. Capability flags constrain available actions.
#pragma once
#include "impact_material.hpp"
#include <span>
#include <vector>

namespace top::range {
enum Capability : unsigned {
    movable=1, graspable=2, portable=4, pushable=8, pullable=16, throwable=32,
    storage=64, hinged=128, twoHands=256, droppable=512
};

// Upright rigid boxes. A hinge rotates about its local -X edge. Object IDs
// are stable indices for the lifetime of this world, including while asleep.
struct PhysicalObject {
    Vec center{},half{},velocity{};
    float yaw{},spin{},kg=1,friction=.52f;
    unsigned flags{};
    int host{},owner{};
    int support=-1; // immutable surface (-1), character (-2) or object index
    Vec pivot{};
    float low=0,high=1.68f,target{};
    bool secured{};
    bool latched{},locked{},driving{},sleeping{},lowering{};
    unsigned revision{};
    Skin skin{};
    bool operator==(const PhysicalObject&) const = default;
    bool has(Capability c) const { return (flags&c)!=0; }
    infantry::Frame frame() const { return infantry::Frame{center}.turn(yaw); }
    Vec axes(Vec v) const {
        auto f=frame();
        return {infantry::dot(v,f.x),v.y,infantry::dot(v,f.z)};
    }
    Vec local(Vec point) const { return axes(point-center); }
    Vec handle(float side=1) const { return frame().point({half.x-.105f,-.04f,side*(half.z+.046f)}); }
    void rotate(float angle) {
        yaw=angle;
        if(has(hinged)) center=pivot+frame().x*half.x;
    }
    float trace(Vec eye,Vec dir,float limit,float minimum=0,float pad=0) const {
        Vec h=half+Vec{pad,pad,pad};
        return boxEntry({h*(-1),h},local(eye),axes(dir),limit,minimum);
    }
    bool touches(Vec feet,float height,float radius=.32f) const {
        if(feet.y>=center.y+half.y || feet.y+height<=center.y-half.y) return false;
        Vec q=local(feet);
        return length2(std::max(0.f,std::abs(q.x)-half.x),std::max(0.f,std::abs(q.z)-half.z))<radius*radius;
    }
    bool overlaps(const PhysicalObject& b) const {
        Vec d=b.center-center;
        if(std::abs(d.y)>=half.y+b.half.y-.00001f) return false;
        float reach=half.x+half.z+b.half.x+b.half.z;
        if(std::abs(d.x)>reach || std::abs(d.z)>reach) return false;
        auto f=frame(),g=b.frame();
        auto extent=[](const infantry::Frame& a,Vec h,Vec axis) {
            return h.x*std::abs(infantry::dot(a.x,axis))+h.z*std::abs(infantry::dot(a.z,axis));
        };
        for(Vec axis:{f.x,f.z,g.x,g.z})
            if(std::abs(infantry::dot(d,axis))>=extent(f,half,axis)+extent(g,b.half,axis)-.00001f) return false;
        return true;
    }
    bool intersects(Box b) const {
        return overlaps(PhysicalObject{(b.lo+b.hi)*.5f,(b.hi-b.lo)*.5f});
    }
};
using Objects=std::vector<PhysicalObject>;
using ObjectView=std::span<const PhysicalObject>;
inline bool blockedByObject(ObjectView list,Vec start,Vec dir,float distance,float pad=0) {
    for(auto& o:list) if(o.trace(start,dir,distance,0,pad)>=0) return true;
    return false;
}
} // namespace top::range
