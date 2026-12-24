// windows.cpp and yard.cpp use this file to project the early yard movement experiment onto the window.
// It uses world.hpp to advance the early yard movement experiment.
#pragma once

#include "world.hpp"
#include <string>
#include <vector>

namespace top::yard {
using Colour = std::uint32_t;
constexpr Colour dark = 0x101d22, light = 0xecf2e6, mint = 0x49ffd5, amber = 0xffc96b;

struct Surface {
    std::vector<Colour> pixels = std::vector<Colour>(width * height);
    void rect(int x, int y, int w, int h, Colour c) {
        int a = std::clamp(x, 0, width), b = std::clamp(x + w, 0, width);
        for (int r = std::max(0, y); r < std::min(y + h, height); ++r)
            std::fill(pixels.begin() + r * width + a, pixels.begin() + r * width + b, c);
    }
    void disc(int x, int y, int radius_px, Colour c, int thickness = 200) {
        int inner = std::max(0, radius_px - thickness);
        for (int v = -radius_px; v <= radius_px; ++v)
            for (int u = -radius_px; u <= radius_px; ++u) {
                int d = v*v + u*u;
                if (d <= radius_px*radius_px && d >= inner*inner)
                    rect(x + u, y + v, 1, 1, c);
            }
    }
    void text(int x, int y, const std::string& s, Colour c, int k = 2) {
        // Five columns per glyph, least significant bit at the top.
        static constexpr unsigned char glyphs[][5] = {
            {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},
            {127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},
            {62,65,73,73,122},{127,8,8,8,127},{65,65,127,65,65},
            {32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
            {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
            {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},
            {38,73,73,73,50},{1,1,127,1,1},{63,64,64,64,63},
            {31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
            {3,4,120,4,3},{97,81,73,69,67},
            {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},
            {34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
            {62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},
            {38,73,73,73,62},{64,32,16,8,4},{8,8,8,8,8}
        };
        for (char ch : s) {
            int g = ch >= 'A' && ch <= 'Z' ? ch - 'A' :
                    ch >= '0' && ch <= '9' ? ch - '0' + 26 :
                    ch == '/' ? 36 : ch == '-' ? 37 : -1;
            if (g >= 0)
                for (int i = 0; i < 5; ++i)
                    for (int j = 0; j < 7; ++j)
                        if ((glyphs[g][i] >> j) & 1)
                            rect(x + k*i, y + k*j, k, k, c);
            x += 6*k;
        }
    }
};

inline Surface yard_map() {
    Surface v;
    v.rect(0, 0, width, height, dark);
    v.rect(0, 64, width, 502, 0x64694c);
    v.rect(40, 88, 880, 464, 0x343d37);
    v.rect(44, 92, 872, 456, 0x928d79);
    for (int y = 92; y < 548; y += 38)
        for (int x = 44; x < 916; x += 48)
            v.rect(x, y, std::min(47,916-x), 37, 0xa5a18d);
    v.rect(44, 282, 872, 66, 0x656967);
    v.rect(545, 92, 68, 456, 0x656967);
    for (int x = 50; x < 914; x += 40)
        if (x < 520 || x > 610) v.rect(x, 314, 20, 2, 0xbdb79c);
    for (int y = 102; y < 540; y += 38)
        if (y < 260 || y > 350) v.rect(578, y, 2, 18, 0xbdb79c);
    for (int x : {532, 617})
        for (int y = 283; y < 345; y += 10) v.rect(x, y, 9, 5, 0xd2cbb2);
    for (int x : {65, 360, 720})
        for (int i = 0; i < 5; ++i) {
            int y = x == 360 ? 350 : (x == 720 ? 130 : 370);
            v.rect(x + i*35, y, 2, 53, 0xe0d1a9);
            v.rect(x + i*35, y, 34, 2, 0xe0d1a9);
        }
    for (int x = 44; x < 916; x += 16)
        for (int y : {92, 544}) v.rect(x, y, 8, 4, 0xcfc5a3);
    for (int y = 92; y < 548; y += 16)
        for (int x : {44, 912}) v.rect(x, y, 4, 8, 0xcfc5a3);
    unsigned seed = 847;
    auto rng = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 16; };
    for (int i = 0; i < 170; ++i) {
        int x = int(rng() % width), y = int(rng() % 470) + 80;
        if (x > 23 && x < 937 && y > 75 && y < 562) continue;
        v.disc(x+3, y+5, 15, 0x374434);
        for (int j = 0; j < 8; ++j)
            v.disc(x + int(rng()%19)-9, y + int(rng()%17)-8, 9,
                   j < 4 ? 0x455738 : 0x71804a);
    }
    int number = 0;
    for (auto b : obstacles) {
        auto [x,y,w,h] = b;
        ++number;
        const bool rust = number == 1 || number == 5 || number == 8;
        const bool olive = number == 3 || number == 6 || number == 10;
        Colour roof = rust ? 0xba583a : olive ? 0x6a724e : 0x3a6168;
        Colour rib = rust ? 0xdd7851 : olive ? 0x828963 : 0x507880;
        v.rect(x+7, y+9, w, h, 0x424843);
        v.rect(x, y, w, h, 0x293736);
        v.rect(x+2, y+2, w-4, h-7, roof);
        for (int a = 6; a < std::max(w,h)-5; a += 6)
            if (w > h) v.rect(x+a, y+5, 2, h-13, rib);
            else v.rect(x+5, y+a, w-10, 2, rib);
        v.rect(x+2, y+2, w-4, 2, 0xbebba4);
        v.rect(x+6, y+7, 23, 13, 0x253435);
        v.text(x+9, y+10, "C" + std::to_string(100 + number).substr(1), light, 1);
    }
    for (int y = 64; y < 566; ++y)
        for (int x = 0; x < width; ++x) {
            auto& p = v.pixels[y*width+x];
            p = p + (rng()%13)*0x010101u - 0x060606u;
        }
    v.rect(0,0,width,64,dark);
    v.rect(0,566,width,34,dark);
    v.rect(25,15,5,34,mint);
    v.text(43,14,"THE OPEN PROJECT",light);
    v.text(44,38,"MOVEMENT TRIAL  /  YARD 01",0x99b9ba,1);
    v.text(26,576,"WASD  MOVE",light);
    v.text(395,576,"R  RESET",light);
    v.text(811,576,"ESC  EXIT",light);
    return v;
}

class View {
    Surface background_ = yard_map();
    Surface frame_;
public:
    const Surface& draw(const State& s, std::int64_t tick) {
        frame_ = background_;
        auto& v = frame_;
        for (unsigned i = 0; i < targets.size(); ++i) {
            auto [x,y] = targets[i];
            bool active = i == s.reached;
            auto c = active ? mint : i < s.reached ? 0x89aa98u : 0xeeeeccu;
            int r = active ? 20 : 14;
            if (active) v.disc(x,y,23 + int((tick/12)%6),dark,2);
            v.disc(x,y,r+2,dark);
            v.disc(x,y,r,c,active ? 4 : 2);
            v.text(x-5,y-7,std::to_string(i+1),c);
        }
        if (s.reached == targets.size()) v.text(409,25,"ROUTE COMPLETE",mint);
        else v.text(376,25,"REACH CHECKPOINT " + std::to_string(s.reached+1),mint);
        for (unsigned i = 0; i < targets.size(); ++i)
            v.rect(785 + 48*i,27,39,9,i < s.reached ? mint : 0x435455);
        int x = s.x/scale, y = s.y/scale;
        int d = s.dx && s.dy ? 1 : 0;
        int fx = s.dx * (d ? 7 : 10), fy = s.dy * (d ? 7 : 10);
        v.disc(x+3,y+4,10,0x333b33);
        v.disc(x,y,13,dark);
        v.disc(x,y,12,amber,2);
        for (int side : {-1,1}) {
            int step = s.vx || s.vy ? (s.stride / 8000 % 2 ? 3 : -3) * side : 0;
            v.disc(x+side*fy/2+step*fx/10, y-side*fx/2+step*fy/10, 4,0x797f62);
        }
        v.disc(x,y,6,0x313934);
        v.disc(x-1,y-1,5,0xc0bf92);
        v.disc(x+fx,y+fy,3,amber);
        return v;
    }
};
} // namespace top::yard
