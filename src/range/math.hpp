// equipment.hpp and human.hpp use this file to share vector operations, bounds and intersection tests.
// It uses standard scalar maths to keep geometry independent of rendering.
#pragma once
#include <algorithm>
#include <cmath>

namespace top::range {
struct Vec {
    float x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(float k) const { return {x*k,y*k,z*k}; }
    bool operator==(const Vec&) const = default;
};
inline float length2(float x, float z) { return x*x + z*z; }
inline float saturate(float x) { return std::clamp(x,0.f,1.f); }
struct Box { Vec lo, hi; };
// Entry distance along a finite ray. A parallel ray inside a slab is valid.
inline float boxEntry(Box b, Vec eye, Vec dir, float limit, float near_t=0) {
    if (near_t>limit) return -1;
    auto slab=[&](float lo,float hi,float origin,float v) {
        if (v==0) return origin>=lo && origin<=hi;
        float a=(lo-origin)/v, z=(hi-origin)/v;
        near_t=std::max(near_t,std::min(a,z));
        limit=std::min(limit,std::max(a,z));
        return near_t<=limit;
    };
    return slab(b.lo.x,b.hi.x,eye.x,dir.x) && slab(b.lo.y,b.hi.y,eye.y,dir.y)
        && slab(b.lo.z,b.hi.z,eye.z,dir.z) ? near_t : -1.f;
}
} // namespace top::range
