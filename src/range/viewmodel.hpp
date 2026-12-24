// infantry.hpp uses this file to assemble weapon and optic geometry from reusable primitives.
// It uses shapes.hpp to emit consistently wound primitives for meshes and collision.
#pragma once
#include "shapes.hpp"
#include <utility>

namespace top::range {
// Local coordinates in metres, with positive Z pointing down the view.
inline Mesh magazine() {
    MeshBuilder mag;
    mag.box(0,-.263f,.35f,.05f,.157f,.082f,0x383c3b);
    mag.box(0,-.269f,.35f,.056f,.012f,.088f,0x222626);
    for(int i:{-1,1}) for(float z:{.327f,.349f,.371f})
        mag.box(i*.025f,-.248f,z,.003f,.118f,.009f,0x262a29);
    return std::move(mag.mesh);
}
inline void appendMesh(Mesh& out,const Mesh& part) {
    out.insert(out.end(),part.begin(),part.end());
}
inline Mesh reflexMesh() {
    MeshBuilder model;
    constexpr unsigned metal=0x373c3e,rubber=0x202526;
    // Reflex sight with an open octagonal hood and recessed inner rim.
    model.box(0,-.05f,.324f,.072f,.016f,.087f,rubber);
    model.box(0,-.039f,.324f,.061f,.013f,.075f,metal);
    model.box(.041f,-.01f,.324f,.021f,.024f,.027f,metal);
    model.box(0,.037f,.324f,.027f,.009f,.025f,rubber);
    for(int i=0;i<16;++i) {
        auto point=[](int n,float r,float z) {
            float angle=(n+.5f)*.39269908f;
            return Vec{r*std::cos(angle),r*std::sin(angle),z};
        };
        auto band=[&](float a,float z,float b,float w,unsigned tint) {
            model.quad(point(i,a,z),point(i+1,a,z),point(i+1,b,w),point(i,b,w),rgb(tint));
        };
        band(.031f,.295f,.037f,.295f,metal);
        band(.037f,.295f,.04f,.3f,0x656965);
        band(.04f,.3f,.04f,.352f,metal);
        band(.031f,.295f,.031f,.352f,rubber);
        band(.031f,.352f,.04f,.352f,metal);
    }
    return std::move(model.mesh);
}
inline Mesh carbine(bool fitted=true,bool optic=true,bool stock=false) {
    MeshBuilder model;
    constexpr unsigned metal=0x373c3e, rubber=0x202526, sand=0x736b55;
    // The rear section sits behind the first-person camera.
    if(stock) {
        model.box(0,-.095f,.059f,.041f,.036f,.182f,metal);
        model.box(0,-.103f,.016f,.059f,.05f,.126f,rubber);
        model.box(0,-.159f,-.041f,.055f,.112f,.024f,rubber);
        model.box(0,-.165f,-.052f,.058f,.122f,.012f,0x191c1a);
        for(float side:{-1.f,1.f}) {
            float x=side*.024f;
            model.tri({x,-.15f,-.035f},{x,-.09f,-.035f},{x,-.09f,.064f},rgb(0x343731));
            model.box(side*.03f,-.083f,.01f,.004f,.014f,.094f,metal);
        }
    }
    model.box(0,-.114f,.27f,.082f,.056f,.29f,sand);
    model.box(0,-.085f,.265f,.074f,.028f,.27f,metal);
    model.box(0,-.13f,.16f,.065f,.051f,.14f,rubber);
    if(fitted) appendMesh(model.mesh,magazine());
    model.box(0,-.151f,.35f,.068f,.043f,.097f,rubber);
    model.box(0,-.24f,.219f,.045f,.12f,.05f,rubber);
    // Receiver plates, catch, pins and grip ribs visible when canted.
    for(int side:{-1,1}) {
        model.box(side*.041f,-.086f,.305f,.005f,.016f,.16f,0x554f43);
        model.box(side*.041f,-.112f,.341f,.004f,.022f,.086f,0x585544);
        for(float z:{.208f,.31f,.384f}) model.box(side*.042f,-.1f,z,.006f,.009f,.009f,metal);
        model.box(side*.044f,-.082f,.303f,.003f,.007f,.138f,rubber);
        model.box(side*.044f,-.107f,.27f,.011f,.013f,.032f,metal);
        for(int j=0;j<4;++j)
            model.box(side*.05f,-.106f,.259f+.007f*j,.002f,.012f,.003f,0x585a54);
        for(int j=0;j<8;++j)
            model.box(side*.022f,-.232f+.01f*j,.219f,.005f,.004f,.044f,0x3a3b37);
    }
    model.box(0,-.103f,.505f,.066f,.061f,.216f,sand);
    model.box(0,-.08f,.66f,.02f,.02f,.12f,rubber);
    model.box(0,-.084f,.694f,.028f,.028f,.047f,metal);
    model.box(0,-.057f,.365f,.034f,.009f,.46f,rubber);
    for (int side:{-1,1}) {
        model.box(side*.031f,-.059f,.219f,.009f,.004f,.144f,metal);
        model.box(side*.022f,-.058f,.353f,.003f,.002f,.44f,0x5a5341);
    }
    for(int i=0;i<40;++i)
        model.box(0,-.048f,.15f+i*.0115f,.043f,.006f,.006f,metal);
    for(int side:{-1,1}) {
        model.box(side*.047f,-.078f,.22f,.022f,.016f,.065f,rubber);
        for(int i=0;i<8;++i)
            model.box(side*.033f,-.083f,.42f+i*.024f,.004f,.015f,.015f,rubber);
        for(float z:{.18f,.25f,.38f})
            model.box(side*.041f,-.098f,z,.004f,.009f,.009f,metal);
    }
    model.box(0,-.042f,.1615f,.018f,.002f,.003f,0xcac1a2);
    model.box(0,-.042f,.173f,.012f,.002f,.003f,0xcac1a2);
    if(optic) appendMesh(model.mesh,reflexMesh());
    return std::move(model.mesh);
}
inline Mesh brakeMesh() {
    MeshBuilder m;
    for(int i=0;i<20;++i) {
        auto rim=[](int n,float z,float radius) {
            float a=n*.31415927f;
            return Vec{radius*std::cos(a),-.07f+radius*std::sin(a),z};
        };
        auto band=[&](float a,float b,float r,unsigned c) {
            m.quad(rim(i,a,r),rim(i+1,a,r),rim(i+1,b,r),rim(i,b,r),rgb(c));
        };
        band(.71f,.795f,.018f,0x383f41);
        for(float z:{.727f,.748f,.77f}) band(z,z+.009f,.0186f,0x141a1b);
    }
    return std::move(m.mesh);
}
inline Mesh gripMesh() {
    MeshBuilder m;
    m.box(0,-.126f,.49f,.047f,.027f,.07f,0x333839);
    m.box(0,-.225f,.49f,.035f,.1f,.042f,0x252928);
    for(int i=0;i<7;++i) m.box(0,-.218f+i*.012f,.49f,.038f,.004f,.046f,0x414540);
    return std::move(m.mesh);
}
} // namespace top::range
