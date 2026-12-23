#pragma once
#include "animation.hpp"
#include "viewmodel.hpp"

namespace top::range::infantry {
inline void appendSection(std::vector<BodyVertex>& mesh,const Mesh& part,const Frame& f) {
    for(const auto& v:part) mesh.push_back({f.point(v.pos),v.colour,v.material,v.pos});
}
// Rigid joint sections with overlapping cuffs. Bake local geometry once,
// then transform it for both the main view and the PiP pass.
struct Model {
    MeshBuilder part;
    std::array<Mesh,16> sections;
    unsigned fabric;
    float print;
    void finish(int i) { sections[i].swap(part.mesh); }
    void box(Vec c,Vec size,unsigned colour) {
        part.box(c.x,c.y-size.y*.5f,c.z,size.x,size.y,size.z,colour,0);
    }
    // Elliptical cross sections (height, width radius, depth radius).
    void shell(Vec centre,std::initializer_list<Vec> rings,unsigned colour) {
        Vec previous{};
        bool first=true;
        for (Vec ring:rings) {
            auto point=[&](Vec r,int i) {
                float a=(i%12)*pi/6;
                return centre+Vec{r.y*std::cos(a),r.x,r.z*std::sin(a)};
            };
            if (!first) for(int i=0;i<12;++i) {
                Vec a=point(previous,i),b=point(previous,i+1);
                Vec c=point(ring,i+1),d=point(ring,i);
                float material=colour==fabric ? print : 0;
                if (previous.y>0) part.tri(a,b,c,rgb(colour),material);
                if (ring.y>0) part.tri(a,c,d,rgb(colour),material);
            }
            first=false;
            previous=ring;
        }
    }
    void oval(Vec c,Vec radius,unsigned colour) {
        auto [x,y,z]=radius;
        shell(c,{{-y,0,0},{-.66f*y,.78f*x,.78f*z},{0,x,z},
                 {.66f*y,.78f*x,.78f*z},{y,0,0}},colour);
    }
    Model() : fabric(0x747559),print(10) {}
    void goggles(unsigned kit) {
        constexpr unsigned black=0x272824;
        oval({0,.022f,.087f},{.124f,.06f,.065f},black);
        for(float s:{-1.f,1.f}) {
            oval({s*.053f,.022f,.131f},{.054f,.038f,.027f},0x273c43);
            box({s*.053f,.034f,.156f},{.063f,.007f,.004f},0x829a9c);
            oval({s*.117f,-.003f,0},{.033f,.068f,.055f},black);
            oval({s*.135f,-.002f,0},{.023f,.049f,.043f},kit);
        }
    }
    void helmet(unsigned kit) {
        constexpr unsigned trim=0x3c3c2f,black=0x272824;
        shell({},{{.047f,0,0},{.047f,.148f,.168f},{.096f,.142f,.151f},
                  {.151f,.107f,.118f},{.18f,.054f,.063f},{.19f,0,0}},fabric);
        shell({},{{.042f,.148f,.168f},{.061f,.149f,.17f}},trim);
        box({0,.1f,.155f},{.066f,.066f,.028f},black);
        box({0,.101f,.174f},{.038f,.042f,.018f},kit);
        for(float s:{-1.f,1.f}) box({s*.137f,.085f,0},{.02f,.038f,.135f},trim);
        // Helmet rail fasteners, rear battery case and headset boom.
        box({0,.079f,-.159f},{.122f,.069f,.042f},trim);
        for(float side:{-1.f,1.f}) {
            for(int n=-2;n<=2;++n)
                box({side*.148f,.087f,n*.027f},{.009f,.013f,.013f},black);
            box({side*.059f,.08f,-.178f},{.014f,.074f,.012f},black);
        }
    }
    void jacket() {
        shell({},{{-.06f,0,0},{-.04f,.19f,.14f},{.19f,.176f,.134f},
                  {.41f,.237f,.144f},{.49f,.177f,.112f},{.53f,0,0}},fabric);
    }
    void pack(unsigned kit) {
        constexpr unsigned trim=0x3c3c2f;
        shell({0,0,-.184f},{{.097f,0,0},{.11f,.139f,.066f},{.154f,.17f,.083f},
            {.34f,.166f,.098f},{.441f,.154f,.089f},{.486f,.117f,.064f},{.5f,0,0}},kit);
        shell({0,0,-.259f},{{.124f,0,0},{.146f,.126f,.044f},{.28f,.13f,.057f},
            {.35f,.112f,.05f},{.37f,0,0}},kit);
        for(float y:{.18f,.224f,.268f,.312f}) {
            box({0,y,-.312f},{.198f,.018f,.009f},trim);
            for(int i=-2;i<=2;++i)
                box({i*.04f,y,-.318f},{.035f,.016f,.006f},kit);
        }
        for(float s:{-1.f,1.f}) {
            box({s*.083f,.386f,-.27f},{.025f,.129f,.022f},trim);
            box({s*.083f,.385f,-.284f},{.034f,.047f,.014f},0x23251e);
            box({s*.083f,.38f,-.293f},{.022f,.008f,.007f},kit);
            box({s*.155f,.25f,-.18f},{.026f,.029f,.128f},trim);
        }
        box({0,.43f,-.278f},{.123f,.035f,.01f},trim);
    }
    void vestShell(unsigned kit) {
        shell({},{{.06f,0,0},{.065f,.199f,.153f},{.355f,.225f,.17f},
                  {.463f,.152f,.141f},{.472f,0,0}},kit);
    }
    void vestWebbing(unsigned kit) {
        constexpr unsigned trim=0x3c3c2f,web=0x968566,black=0x272824;
        for(int i=-1;i<=1;++i) {
            float x=i*.099f;
            box({x,.19f,.184f},{.088f,.155f,.073f},trim);
            box({x,.231f,.181f},{.071f,.134f,.05f},black);
            box({x,.182f,.195f},{.085f,.123f,.064f},kit);
            for(float y:{.15f,.192f,.23f}) box({x,y,.229f},{.079f,.012f,.008f},web);
        }
        for(float s:{-1.f,1.f}) {
            box({s*.126f,.4f,.116f},{.063f,.172f,.054f},trim);
            box({s*.126f,.492f,0},{.063f,.048f,.231f},kit);
            box({s*.126f,.408f,.151f},{.056f,.036f,.025f},black);
            box({s*.21f,.113f,-.044f},{.085f,.147f,.118f},kit);
        }
        box({-.144f,.443f,-.169f},{.071f,.171f,.079f},black);
        box({-.144f,.631f,-.169f},{.009f,.234f,.009f},black);
        box({0,.365f,.165f},{.14f,.061f,.015f},trim);
        box({0,.365f,.174f},{.089f,.011f,.006f},web);
    }
    explicit Model(bool scout) {
        fabric=scout ? 0x747559 : 0x777661;
        print=scout ? 10.f : 11.f;
        unsigned kit=scout ? 0x524e3c : 0x70634a;
        constexpr unsigned trim=0x3c3c2f,black=0x272824,boot=0x584a3a;
        oval({0,.01f,0},{.202f,.144f,.14f},fabric);
        oval({0,.084f,0},{.214f,.057f,.15f},trim);
        box({0,.085f,.145f},{.08f,.048f,.025f},black);
        finish(0);
        // Jacket, plate carrier, webbing, magazines and pack.
        jacket();
        vestShell(kit);
        pack(kit);
        vestWebbing(kit);
        oval({0,.531f,0},{.112f,.095f,.108f},trim);
        finish(1);
        // Balaclava, goggle gasket, smoked lenses, headset and helmet shell.
        oval({0,.005f,.01f},{.111f,.149f,.119f},0x373931);
        oval({0,-.043f,.087f},{.086f,.076f,.064f},0x484a3c);
        goggles(kit);
        helmet(kit);
        part.beam({.142f,-.02f,.017f},{.119f,-.069f,.146f},.009f,black);
        part.beam({.119f,-.069f,.146f},{.046f,-.066f,.166f},.009f,black);
        oval({.043f,-.066f,.164f},{.028f,.015f,.018f},black);
        finish(2);
        part.mesh=carbine(true,true,true);
        for(auto& v:part.mesh) v.material=0;
        box({0,-.161f,.205f},{.043f,.117f,.051f},black);
        finish(3);
        for(int i:{0,1}) {
            float side=i ? 1.f : -1.f;
            int k=4+i*6;
            shell({},{{-.467f,0,0},{-.427f,.083f,.086f},{-.32f,.087f,.088f},
                      {-.245f,.095f,.104f},{-.07f,.103f,.122f},{.05f,.084f,.08f},{.08f,0,0}},fabric);
            box({side*.091f,-.221f,0},{.063f,.155f,.147f},kit);
            box({side*.104f,-.173f,0},{.061f,.047f,.151f},trim);
            finish(k);
            shell({},{{-.461f,0,0},{-.385f,.073f,.071f},{-.32f,.067f,.078f},
                      {-.18f,.086f,.091f},{-.09f,.075f,.081f},{.028f,.079f,.082f},{.068f,0,0}},fabric);
            oval({0,0,.056f},{.084f,.098f,.051f},trim);
            oval({0,-.009f,.092f},{.061f,.073f,.023f},kit);
            for(float y:{-.058f,.026f})
                oval({0,y,0},{.087f,.017f,.091f},trim);
            box({side*.078f,-.056f,0},{.018f,.034f,.051f},black);
            finish(k+1);
            oval({0,-.026f,.043f},{.078f,.073f,.145f},boot);
            oval({0,.035f,0},{.073f,.104f,.082f},boot);
            box({0,-.09f,.041f},{.145f,.03f,.273f},black);
            for(float z:{.07f,.095f,.12f}) box({0,.024f,z},{.09f,.012f,.011f},trim);
            finish(k+2);
            shell({},{{-.38f,0,0},{-.33f,.068f,.075f},{-.23f,.076f,.079f},
                      {-.09f,.089f,.093f},{.027f,.081f,.082f},{.072f,0,0}},fabric);
            box({side*.075f,-.139f,0},{.036f,.129f,.108f},kit);
            box({side*.094f,-.115f,0},{.006f,.041f,.091f},scout ? 0x829ba2 : 0xc39743);
            for(int j=0;j<3;++j)
                box({side*.099f,-.162f,.031f*(j-1)},{.009f,.02f,.014f},trim);
            finish(k+3);
            shell({},{{-.34f,0,0},{-.305f,.045f,.05f},{-.23f,.055f,.06f},
                      {-.105f,.072f,.073f},{.01f,.068f,.068f},{.048f,0,0}},fabric);
            oval({0,.005f,-.028f},{.068f,.075f,.059f},trim);
            oval({0,-.27f,0},{.061f,.039f,.06f},kit);
            finish(k+4);
            oval({},{.056f,.059f,.07f},trim);
            for(int j=0;j<4;++j)
                box({side*.031f,-.024f+j*.015f,.034f},{.042f,.012f,.049f},black);
            finish(k+5);
        }
    }
    void skin(const Pose& pose,std::vector<BodyVertex>& mesh) const {
        auto append=[&](int section,const Frame& f) {
            appendSection(mesh,sections[section],f);
        };
        append(0,pose.pelvis);
        append(1,pose.chest);
        append(2,pose.head);
        append(3,pose.weapon);
        for(int i:{0,1}) {
            int k=4+i*6;
            append(k,pose.thigh[i]); append(k+1,pose.shin[i]); append(k+2,pose.boot[i]);
            append(k+3,pose.sleeve[i]); append(k+4,pose.forearm[i]); append(k+5,pose.hand[i]);
        }
    }
};
} // namespace top::range::infantry
