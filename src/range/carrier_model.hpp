#pragma once
#include "infantry.hpp"

namespace top::range {
// Sections run from the engine deck to the bow. The two forward ports
// remain open for the crew camera. All dimensions are in vehicle space.
inline void carrierHull(infantry::Model& m) {
    constexpr unsigned olive=0x52604b,rim=0x39453b,steel=0x303535,dark=0x202622;
    struct Section { float z,bottom,belt,roof,width; };
    constexpr Section stations[]={{-3.8f,.18f,.52f,.71f,1.15f},{-3.05f,-.24f,.38f,.94f,1.41f},
        {-1.58f,-.24f,.38f,1.18f,1.45f},{2.36f,-.24f,.38f,1.18f,1.45f},
        {3.22f,.06f,.49f,.68f,1.32f},{3.82f,.39f,.53f,.54f,1.06f}};
    auto panel=[&](Vec a,Vec b,Vec c,Vec d,unsigned paint){m.part.quad(a,b,c,d,rgb(paint));};
    for(float s:{-1.f,1.f}) {
        auto section=[&](Section t) {
            return std::array<Vec,5>{{{0,t.bottom,t.z},{s*.88f,t.bottom,t.z},
                {s*t.width,t.belt,t.z},{s*t.width*.73f,t.roof,t.z},{0,t.roof,t.z}}};
        };
        auto prev=section(stations[0]);
        for(int i=0;i<6;++i) {
            auto q=section(stations[i]);
            if(i==0 || i==5) {
                panel(q[0],q[1],q[2],q[4],rim);
                m.part.tri(q[2],q[3],q[4],rgb(olive));
            }
            if(i) for(int j=0;j<4;++j) {
                if(i==4 && j==3) continue;
                panel(prev[j],q[j],q[j+1],prev[j+1],j<2 ? rim : olive);
            }
            prev=q;
        }
        m.box({s*.99f,.91f,2.77f},{.11f,.51f,.09f},rim);
        m.box({s*1.05f,.46f,3.42f},{.27f,.23f,.15f},steel);
        m.oval({s*1.05f,.46f,3.506f},{.092f,.092f,.026f},0xe8dfb2);
        m.box({s*.95f,.52f,-3.815f},{.26f,.09f,.04f},0xad4737);
        m.box({s*1.306f,.25f,.19f},{.16f,.12f,.75f},rim);
        m.box({s*1.395f,.49f,.19f},{.064f,.27f,.78f},olive);
        m.box({s*1.438f,.55f,.38f},{.042f,.04f,.2f},steel);
        m.box({s*1.29f,.63f,-2.61f},{.2f,.18f,1.57f},steel);
        for(int i=0;i<10;++i) m.box({s*.58f,.96f,-2.98f+i*.083f},{.65f,.04f,.043f},dark);
        for(float z:{-1.13f,-.48f,1.29f,1.86f})
            m.box({s*1.23f,.84f,z},{.12f,.105f,.24f},dark);
        m.shell({s*.51f,1.19f,1.88f},{{0,.38f,.34f},{.05f,.36f,.33f},{.05f,0,0}},rim);
    }
    panel({-1.05f,1.18f,2.36f},{1.05f,1.18f,2.36f},{1.05f,1.13f,2.51f},{-1.05f,1.13f,2.51f},rim);
    for(float s:{-1.f,1.f}) {
        m.box({s*.55f,.702f,2.53f},{.94f,.04f,.39f},steel);
        m.box({s*.78f,.58f,2.34f},{.23f,.15f,.04f},rim);
        m.box({s*1.33f,.69f,-2.58f},{.19f,.055f,1.39f},rim);
        for(int j=0;j<4;++j) m.box({s*.78f,.365f+j*.065f,-3.821f},{.32f,.036f,.02f},steel);
    }
    for(float x:{.32f,.49f,.66f}){
        m.oval({x,.64f,2.34f},{.072f,.072f,.021f},rim);
        m.oval({x,.64f,2.328f},{.061f,.061f,.021f},dark);
    }
    m.box({0,.92f,2.77f},{.072f,.56f,.1f},rim);
    m.box({0,.58f,2.53f},{1.94f,.24f,.35f},dark);
    m.shell({0,1.18f,.59f},{{0,.73f,.74f},{.13f,.73f,.74f},{.57f,.43f,.47f},
        {.6f,.4f,.43f},{.6f,0,0}},olive);
    m.box({0,1.5f,1.24f},{.44f,.35f,.28f},rim);
    m.part.beam({0,1.54f,1.34f},{0,1.62f,2.93f},.082f,steel);
    m.part.beam({-.17f,1.52f,1.34f},{-.17f,1.56f,2.1f},.042f,dark);
    m.part.beam({-.88f,1.12f,-1.25f},{-.88f,2.68f,-1.45f},.016f,dark);
}
}
