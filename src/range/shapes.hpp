// Forest and rigid asset builders use these primitives to produce consistently wound geometry.
// Mesh stores the triangles and sight queries use their surface labels for collision.
#pragma once
#include "sight.hpp"
#include "mesh.hpp"

namespace top::range {
inline Vec rgb(unsigned c) {
    return {float(c>>16)/255,float((c>>8)&255)/255,float(c&255)/255};
}
struct MeshOutput {
    Mesh mesh;
    void tri(Vec a,Vec b,Vec c,Vec colour,float m=0,Surface=Surface::ordinary) {
        for(auto p:{a,b,c}) mesh.push_back({p,colour,m});
    }
};

// A single tessellation order for static collision, scenery and visual models.
template<class Output>
struct Shapes : Output {
    using Output::tri;
    void quad(Vec a,Vec b,Vec c,Vec d,Vec colour,float m=0,Surface surface=Surface::ordinary) {
        tri(a,b,c,colour,m,surface); tri(a,c,d,colour,m,surface);
    }
    void box(float x,float y,float z,float w,float h,float d,unsigned colour,
             float m=2,Surface surface=Surface::ordinary) {
        Vec a{x-w/2,y,z-d/2}, b{x+w/2,y+h,z+d/2};
        Vec u{w,0,0},v{0,h,0},s{0,0,d},c=rgb(colour);
        quad(a,a+u,a+u+v,a+v,c,m,surface);
        quad(a,a+s,a+s+v,a+v,c,m,surface);
        quad(b,b-u,b-u-v,b-v,c,m,surface);
        quad(b,b-s,b-s-v,b-v,c,m,surface);
        quad(a+v,a+v+u,b,a+v+s,c,m,surface);
        quad(a,a+u,a+u+s,a+s,c*.7f,m,surface);
    }
    void beam(Vec a,Vec b,float w,unsigned colour) {
        Vec u{w,0,0},v{0,0,w},c=rgb(colour);
        quad(a-u,b-u,b+u,a+u,c);
        quad(a-v,b-v,b+v,a+v,c);
    }
};
using MeshBuilder=Shapes<MeshOutput>;
} // namespace top::range
