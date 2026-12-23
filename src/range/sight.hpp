#pragma once
#include "scene.hpp"

namespace top::range {
inline int bearing(float yaw) {
    return (int(std::round(yaw*57.2957795f))%360+360)%360;
}

// Keep positions only. Nearby triangles are usually emitted together, so
// reject whole batches before doing two-sided ray/triangle intersections.
class Sight {
    struct Batch { Box bounds; std::size_t start,end; };
    std::vector<Vec> points;
    std::vector<Batch> batches;
    static float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
    static Vec cross(Vec a, Vec b) {
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
    static bool overlaps(Box b, Vec eye, Vec dir, float limit) {
        float near_t=0;
        auto slab=[&](float lo,float hi,float origin,float v) {
            if (v==0) return origin>=lo && origin<=hi;
            float a=(lo-origin)/v, z=(hi-origin)/v;
            near_t=std::max(near_t,std::min(a,z));
            limit=std::min(limit,std::max(a,z));
            return near_t<=limit;
        };
        return slab(b.lo.x,b.hi.x,eye.x,dir.x) && slab(b.lo.y,b.hi.y,eye.y,dir.y)
            && slab(b.lo.z,b.hi.z,eye.z,dir.z);
    }
public:
    explicit Sight(const Mesh& mesh) {
        constexpr std::size_t size=32*3;
        points.reserve(mesh.size());
        for (const auto& vertex:mesh) points.push_back(vertex.pos);
        for (std::size_t i=0;i<points.size();i+=size) {
            Vec lo=points[i],hi=lo;
            auto end=std::min(i+size,points.size());
            for (auto j=i+1;j<end;++j) {
                Vec v=points[j];
                lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};
                hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};
            }
            batches.push_back({{lo,hi},i,end});
        }
    }
    // Slant distance in metres. Match the camera clipping planes.
    float measure(const Player& p) const {
        Vec eye=p.camera(),dir=p.look();
        float best=500;
        for (const auto& batch:batches) {
            if (!overlaps(batch.bounds,eye,dir,best)) continue;
            for (auto i=batch.start;i+2<batch.end;i+=3) {
                Vec a=points[i],u=points[i+1]-a,v=points[i+2]-a;
                Vec h=cross(dir,v);
                float det=dot(u,h);
                if (std::abs(det)<1e-8f) continue;
                Vec s=eye-a;
                float x=dot(s,h)/det;
                if (x<0 || x>1) continue;
                Vec q=cross(s,u);
                float y=dot(dir,q)/det;
                if (y<0 || x+y>1) continue;
                float t=dot(v,q)/det;
                if (t>=.08f && t<best) best=t;
            }
        }
        return best<500 ? best : -1;
    }
};
} // namespace top::range
