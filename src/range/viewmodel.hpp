#pragma once
#include "scene.hpp"
#include <utility>

namespace top::range {
// Local coordinates in metres, with positive Z pointing down the view.
inline Mesh carbine() {
    Scene model(Scene::Empty{});
    constexpr unsigned metal=0x373c3e, rubber=0x202526, sand=0x978666;
    model.box(0,-.114f,.27f,.082f,.056f,.29f,sand);
    model.box(0,-.085f,.265f,.074f,.028f,.27f,metal);
    model.box(0,-.13f,.16f,.065f,.051f,.14f,rubber);
    model.box(0,-.245f,.35f,.05f,.135f,.082f,metal);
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
} // namespace top::range
