#pragma once
#include "inventory.hpp"
#include "panel_canvas.hpp"

namespace top::range {
class KitArt : public PanelCanvas {
protected:
    static constexpr unsigned black=0x0c1114,dark=0x262e30,steel=0x556064,
        rim=0x8b9698,tan=0xbda477,earth=0x766342,moss=0x6c7457,canvas=0x9ba284,
        lens=0x38727a,glint=0x97d3cd;
    // Item centres are shared by the equipped slots, storage and weapon strip.
    void icon(int x,int y,Item item) {
        auto r=[&](int a,int b,int w,int h,int radius,unsigned c){tile(x+a,y+b,w,h,radius,c);};
        auto l=[&](int a,int b,int u,int v,float w,unsigned c){line(x+a,y+b,x+u,y+v,w,c);};
        auto dot=[&](int a,int b,int d,unsigned c){disc(x+a,y+b,d,c);};
        switch(item) {
        case Item::helmet:
            dot(0,1,19,0x494c3a); dot(-1,0,18,moss);dot(-3,-3,14,0x858c66);
            r(-22,2,43,9,4,black);r(-21,0,41,7,3,canvas);
            r(1,-1,17,17,5,0x474e37);r(3,0,14,13,4,moss);
            r(-8,-9,24,5,2,0x4a513e);r(-10,-8,20,2,1,canvas);
            dot(8,5,4,dark);dot(8,5,2,steel);
            l(-16,-5,-7,-13,2,canvas);l(4,-14,10,-11,2,0x555d41);break;
        case Item::goggles:
            l(-19,-5,19,-5,10,black);
            for(int a:{-19,1}) {
                r(a,-10,19,21,7,steel);r(a+1,-9,17,19,7,black);
                r(a+3,-7,13,14,5,0x203e46);r(a+3,-7,13,8,4,lens);
                l(a+5,-3,a+8,-6,1.5f,glint);
            } break;
        case Item::radio:
            l(-9,-20,-9,-3,3,black);r(3,-15,6,7,2,rim);
            r(-13,-10,26,31,4,black);r(-11,-9,22,27,3,0x4e564b);
            r(-8,-6,16,7,1,0x92b49b);l(-6,-3,0,-3,1,0x304030);
            for(int a=5;a<16;a+=3) r(-8,a,16,2,1,black);
            r(-14,-4,3,6,1,tan); break;
        case Item::compass:
            dot(0,0,20,black);dot(0,0,18,tan);dot(0,0,16,dark);
            for(int n=0;n<12;++n) {
                float a=n*.523599f;
                l(int(12*std::cos(a)),int(12*std::sin(a)),int(14*std::cos(a)),int(14*std::sin(a)),1,canvas);
            }
            l(0,0,4,-10,3,0xe66c50);l(0,0,-4,10,3,0xe2dfc8);dot(0,0,3,tan); break;
        case Item::aid:
        case Item::dressing: {
            bool aid=item==Item::aid;
            int a=aid ? 17 : 12;
            r(-a,-16,2*a,34,6,aid ? earth : 0x888773);
            r(-a,-17,2*a-2,31,5,aid ? tan : 0xddd9c0);
            r(-a+3,-14,2*a-8,3,1,aid ? 0xdac599 : 0xf1f0dc);
            r(-a+3,10,2*a-8,2,1,aid ? earth : 0x96937c);
            l(-7,-1,5,-1,4,0x9c4638);l(-1,-7,-1,5,4,0x9c4638);
            break;
        }
        case Item::water:
            r(-7,-20,14,8,2,black);r(-6,-19,12,2,1,steel);
            r(-15,-13,30,34,10,0x434d3d);r(-15,-14,27,32,9,moss);
            r(-11,-11,8,22,4,0x878e70);r(-15,-1,30,10,2,0x4f553f);
            r(-4,-1,8,10,2,tan);r(-2,1,4,6,1,earth);break;
        case Item::tools:
            r(-10,-16,20,15,4,steel);r(-7,-13,14,7,2,black);
            r(-21,-9,42,26,4,black);r(-20,-10,40,23,3,earth);r(-20,-10,40,8,3,tan);
            l(-19,-1,19,-1,2,dark);for(int a:{-14,9}) r(a,-5,5,9,1,rim);break;
        case Item::mag:
            for(int i=0;i<4;++i) {
                int a=3+i*4;
                l(a-5,-16,a-7,1,6,black);l(a-7,1,a-13,17,6,black);
                l(a-5,-16,a-7,1,3,steel);l(a-7,1,a-13,17,3,steel);
                l(a-6,-14,a-8,1,1,rim);
            }
            r(-5,-20,18,4,1,tan);r(-6,-17,19,6,1,dark);l(-13,16,3,21,4,black);break;
        case Item::reflex:
            r(-17,9,35,7,2,black);r(-12,5,24,6,2,steel);
            r(-15,-15,30,23,8,rim);r(-14,-14,28,22,7,dark);r(-11,-11,22,16,5,black);
            r(-9,-9,18,12,4,0x23434a);l(-7,-5,-5,-7,1.3f,glint);
            dot(0,-3,2,0xff6148);r(14,-6,5,10,2,steel);break;
        case Item::brake:
            l(-12,12,12,-12,15,black);l(-12,10,10,-12,12,steel);
            l(-13,8,8,-13,2,rim);
            for(int i=-7;i<=6;i+=6) l(i-2,-i-2,i+4,-i+4,3,black);
            dot(12,-12,7,0x343d40);dot(12,-12,4,black);break;
        case Item::grip:
            l(1,-11,-3,15,15,black);l(0,-11,-4,15,11,steel);
            for(int i=0;i<6;++i) l(-5-i/2,-6+i*4,5-i/2,-5+i*4,2,dark);
            r(-13,-18,28,10,3,black);r(-11,-17,24,4,2,rim);break;
        }
    }

    // Side elevation in the inventory. The profile follows the same
    // sockets and magazine well as the first-person model.
    void profile(int x,int y,Fittings parts,bool mag) {
        auto r=[&](int a,int b,int w,int h,int radius,unsigned c){tile(x+a,y+b,w,h,radius,c);};
        auto l=[&](int a,int b,int u,int v,float w,unsigned c){line(x+a,y+b,x+u,y+v,w,c);};
        auto d=[&](int a,int b,int radius,unsigned c){disc(x+a,y+b,radius,c);};
        r(30,-5,120,10,3,black);r(32,-4,110,3,1,steel);
        r(24,-8,34,16,3,dark);r(25,-7,31,2,1,rim);
        if(parts.brake) {
            r(0,-9,38,18,4,steel);r(1,-8,34,2,1,rim);
            for(int i:{7,16,25}) r(i,-5,5,10,2,black);
        }
        r(113,-15,122,32,5,earth);r(114,-14,122,26,4,tan);
        r(115,-11,117,3,1,0xdcc79b);r(120,3,109,6,2,0x88714b);
        for(int i=0;i<8;++i) {r(121+i*13,-5,9,4,2,dark);r(122+i*13,5,6,2,1,black);}
        r(125,14,90,5,2,black);
        if(parts.grip) {
            l(166,17,170,42,16,dark);l(162,18,166,41,3,steel);
            for(int i=0;i<5;++i) l(164+i,21+4*i,173+i,21+4*i,1,black);
            r(150,15,33,7,2,steel);
        }
        if(mag) {
            for(int i=0;i<5;++i) {
                int a=242+i*6;
                l(a,13,a-3,32,9,dark);l(a-3,32,a-10,47,9,dark);
                l(a-2,19,a-5,32,1.5f,steel);l(a-5,32,a-11,45,1.5f,steel);
            }
            l(227,44,258,51,5,black);
        }
        r(226,-16,122,33,5,0x7d7056);r(227,-15,121,17,3,0xb6a17a);
        r(231,-13,111,2,1,0xddc99e);r(232,8,45,15,3,0x998566);
        r(259,-9,57,9,3,dark);r(262,-8,36,3,1,rim);
        r(313,-12,17,15,3,earth);r(315,-10,11,7,2,black);
        for(int a:{234,267,306,334}) {d(a,6,3,black);d(a,6,2,rim);}
        l(278,16,281,28,3,dark);l(281,28,311,28,3,dark);l(295,16,298,23,3,steel);
        l(320,17,334,43,20,dark);l(313,19,325,43,2,steel);
        for(int i=0;i<5;++i) l(318+2*i,22+4*i,328+2*i,19+4*i,1,black);
        r(346,-11,83,15,4,dark);r(347,-10,76,3,1,steel);
        l(379,0,442,20,12,earth);r(379,-15,80,18,4,tan);r(382,-13,72,3,1,0xdec493);
        r(435,-10,27,37,4,tan);r(453,-16,10,47,4,black);r(441,8,6,12,3,earth);
        r(117,-19,229,5,1,dark);
        for(int i=0;i<38;++i) r(118+6*i,-21,4,3,1,steel);
        if(parts.reflex) {
            r(263,-27,46,8,2,black);r(268,-43,35,19,5,steel);
            r(271,-41,29,15,4,dark);r(266,-41,5,14,2,lens);
            d(289,-34,7,black);d(289,-34,5,steel);l(287,-32,291,-36,1,rim);
        }
    }
};
} // namespace top::range
