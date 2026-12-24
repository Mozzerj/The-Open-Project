// player.hpp uses this file to represent movement intent and character traversal state.
// It uses math.hpp to share vector operations, bounds and intersection tests.
#pragma once
#include "math.hpp"
#include <array>
#include <span>

namespace top::range {
// Tight clearance tests supplement the ordinary walking cylinder. Keep
// volumes in the character frame, independent of the viewing direction.
struct BodyClearance {
    Vec feet,ahead;
    float eye;
    bool pack;
    bool intersects(const Box& box) const {
        float low=box.lo.y-feet.y,high=box.hi.y-feet.y;
        if(high<=.001f || low>=eye+.14f) return false;
        auto part=[&](float along,float bottom,float top,float radius) {
            if(low>=top || high<=bottom) return false;
            Vec q=feet+ahead*along;
            return length2(q.x-std::clamp(q.x,box.lo.x,box.hi.x),
                           q.z-std::clamp(q.z,box.lo.z,box.hi.z))<radius*radius;
        };
        float flat=saturate((.88f-eye)/.46f);
        return part(0,eye-.18f,eye+.14f,.18f) ||
               part(-.28f*flat,0,eye*.88f,.31f) ||
               (flat>0 && (part(-.84f*flat,0,.32f,.26f) || part(-1.37f*flat,0,.23f,.26f))) ||
               (pack && part(-.25f-.25f*flat,eye*.40f,eye+.10f,.21f));
    }
    bool fits(std::span<const Box> obstacles) const {
        return std::none_of(obstacles.begin(),obstacles.end(),[&](const Box& b){return intersects(b);});
    }
};
enum class Crossing { none,step,vault,mount,window,descend };
struct Traversal {
    Crossing kind{};
    Vec start{},edge{},end{},direction{};
    int tick{},duration{},hands{};
    float eye{},initialEye{};
    bool active() const { return kind!=Crossing::none; }
    bool operator==(const Traversal&) const = default;
    struct Sample { Vec feet; float eye; };
    Sample sample(float t) const {
        auto ease=[](float f){ f=saturate(f); return f*f*(3-2*f); };
        Vec approach=kind==Crossing::descend ? start : edge-direction*.34f;
        Vec at=start+(approach-start)*ease(t/.38f)+(end-approach)*ease((t-.38f)/.37f);
        at.y=start.y+(edge.y-start.y)*ease((t-.08f)/.30f)+(end.y-edge.y)*ease((t-.75f)/.25f);
        if(t>=.38f && t<=.75f) at.y=edge.y;
        if(t>=1) at=end;
        return {at,initialEye+(eye-initialEye)*ease(t/.30f)};
    }
};
} // namespace top::range
