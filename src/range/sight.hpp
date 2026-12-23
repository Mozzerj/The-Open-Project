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
    std::vector<unsigned char> materials;
    std::vector<Batch> batches;
    static float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
    static Vec cross(Vec a, Vec b) {
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
public:
    explicit Sight(const Mesh& mesh) {
        constexpr std::size_t size=32*3;
        points.reserve(mesh.size());
        materials.reserve(mesh.size()/3);
        for (const auto& vertex:mesh) {
            if (points.size()%3==0) materials.push_back(static_cast<unsigned char>(vertex.material));
            points.push_back(vertex.pos);
        }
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
        return trace(p.camera(),p.look(),500,.08f);
    }
    // Unit direction and inclusive segment ends, including thin surfaces.
    float trace(Vec eye,Vec dir,float limit,float minimum=0,int* material=nullptr) const {
        float best=limit;
        bool found=false;
        for (const auto& batch:batches) {
            if (boxEntry(batch.bounds,eye,dir,best)<0) continue;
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
                if (t>=minimum && t<=best) {
                    best=t;
                    found=true;
                    if (material) *material=materials[i/3];
                }
            }
        }
        return found ? best : -1;
    }
};
} // namespace top::range
