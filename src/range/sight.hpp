// contact_view.hpp and queries.hpp use this file to find the nearest indexed static triangle and its surface type.
// Scene seals ordered batches for stackless traversal. Player supplies the measurement ray.
#pragma once
#include "player.hpp"
#include <cstdint>
#include <vector>

namespace top::range {
enum class Surface : std::uint8_t { ordinary, panel, steel, demonstration, crate, timber };

inline int bearing(float yaw) {
    return (int(std::round(yaw*57.2957795f))%360+360)%360;
}

// Keep positions only. Nearby triangles are usually emitted together, so
// reject whole batches before doing two-sided ray/triangle intersections.
class Sight {
    static constexpr std::size_t batchVertices=32*3;
    struct Batch { Box bounds; std::size_t start,end; };
    std::vector<Vec> points;
    std::vector<Surface> surfaces;
    std::vector<Batch> batches;
    // Keep source order even on exact ties. A miss skips a contiguous subtree,
    // a hit simply advances to the next node. Leaves cover up to four batches.
    struct Node { Box bounds; std::size_t end,skip; };
    std::vector<Node> tree;
    Box split(std::size_t first,std::size_t end) {
        auto index=tree.size();
        tree.emplace_back();
        auto join=[](Box a,Box b) {
            return Box{{std::min(a.lo.x,b.lo.x),std::min(a.lo.y,b.lo.y),std::min(a.lo.z,b.lo.z)},
                       {std::max(a.hi.x,b.hi.x),std::max(a.hi.y,b.hi.y),std::max(a.hi.z,b.hi.z)}};
        };
        Box box=batches[first].bounds;
        if(end-first<=4) {
            for(auto i=first+1;i<end;++i) box=join(box,batches[i].bounds);
        } else {
            auto middle=first+(end-first)/2;
            auto left=split(first,middle);
            box=join(left,split(middle,end));
        }
        tree[index]={box,end,tree.size()};
        return box;
    }
    static float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
    static Vec cross(Vec a, Vec b) {
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
public:
    float (*outerGround)(Vec,Vec,float,float){};
    void reserve(std::size_t vertices) {
        points.reserve(vertices);
        surfaces.reserve(vertices/3);
        batches.reserve(vertices/batchVertices+1);
    }
    void triangle(Vec a,Vec b,Vec c,Surface surface=Surface::ordinary) {
        if(!tree.empty()) tree.clear();
        if(points.size()%batchVertices==0)
            batches.push_back({{a,a},points.size(),points.size()});
        auto& batch=batches.back();
        auto& lo=batch.bounds.lo;
        auto& hi=batch.bounds.hi;
        for(Vec v:{a,b,c}) {
            points.push_back(v);
            lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};
            hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};
        }
        batch.end=points.size();
        surfaces.push_back(surface);
    }
    void seal() {
        if(batches.size()<16 || !tree.empty()) return;
        tree.reserve(batches.size());
        split(0,batches.size());
    }
    std::size_t indexBytes() const { return tree.capacity()*sizeof(Node); }
    std::size_t vertexCount() const { return points.size(); }
    // Slant distance in metres. Match the camera clipping planes.
    float measure(const Player& p) const {
        return trace(p.camera(),p.look(),500,.08f);
    }
    // Unit direction and inclusive segment ends, including thin surfaces.
    float trace(Vec eye,Vec dir,float limit,float minimum=0,Surface* surface=nullptr,Vec* normal=nullptr) const {
        float best=limit;
        bool found=false;
        std::size_t node=0,stop=tree.empty()?batches.size():0;
        for(std::size_t iBatch=0;iBatch<batches.size();) {
            if(iBatch==stop) {
                const auto& n=tree[node++];
                if(boxEntry(n.bounds,eye,dir,best)<0) {
                    node=n.skip;
                    iBatch=stop=n.end;
                } else if(node==n.skip) stop=n.end;
                continue;
            }
            const auto& batch=batches[iBatch++];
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
                    if (surface) *surface=surfaces[i/3];
                    if(normal) {
                        auto n=cross(u,v);
                        *normal=n*((det>0?1.f:-1.f)/std::sqrt(std::max(1e-20f,dot(n,n))));
                    }
                }
            }
        }
        if(outerGround) {
            float t=outerGround(eye,dir,best,minimum);
            if(t>=0 && (!found || t<best)) {
                if(surface) *surface=Surface::ordinary;
                if(normal) *normal={};
                return t;
            }
        }
        return found ? best : -1;
    }
};
} // namespace top::range
