// World authors run this to inspect the Meridia terrain outside the game.
// It samples the island lattice directly for reproducible survey output.
// Run from project root. Authoring output only, never loaded by the game.
#include "../src/range/meridia.hpp"
#include <iostream>
using namespace top::range::island;
int main() {
    Meridia map;
    const auto& plan=map.plan;
    constexpr int n=256,spacing=extent*2/n;
    std::vector<float> heights;
    std::array<std::string,14> paths;
    const char* ink[]={"183949","d1dddf","758f90","516f61","929275","a3a296",
        "a6b776","c2bb79","bca67a","346957","ad9559","c08a54","ecc78b","e6d7a9"};
    for(int j=0;j<n;++j) for(int i=0;i<n;++i)
        heights.push_back(map.elevation(i*spacing-extent+64,j*spacing-extent+64));
    rain(heights,n,16);
    auto& out=std::cout;
    out<<"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1024 1080'>\n"
          "<rect width='1024' height='1080' fill='#183949'/>\n"
          "<g transform='scale(4)'>\n";
    std::string contours;
    for(int j=0;j<n;++j) for(int i=0;i<n;) {
        auto region=[&](int u){return int(sample(plan,u*spacing-extent+64,j*spacing-extent+64).biome);};
        int type=region(i),begin=i;
        do {
            int k=j*n+i;
            auto level=[&](int m){return int(std::max(0.f,heights[m])/200);};
            auto move="M"+std::to_string(i)+" "+std::to_string(j);
            if(i && level(k)!=level(k-1)) contours+=move+"v1";
            if(j && level(k)!=level(k-n)) contours+=move+"h1";
            ++i;
        } while(i<n && region(i)==type);
        if(type) paths[type]+="M"+std::to_string(begin)+" "+std::to_string(j)+"h"+std::to_string(i-begin)+"v1H"+std::to_string(begin)+"Z";
    }
    for(int i=1;i<14;++i) out<<"<path fill='#"<<ink[i]<<"' d='"<<paths[i]<<"'/>\n";
    out<<"<path stroke='#414b46' stroke-width='.28' d='"<<contours<<"'/></g>\n";
    auto u=[](int x){return (extent+x)/32;};
    for(auto lake:plan.lakes) out<<"<ellipse fill='#649ba9' cx='"<<u(lake.centre.x)<<"' cy='"<<u(lake.centre.z)
        <<"' rx='"<<lake.radius.x/32<<"' ry='"<<lake.radius.z/32<<"'/>\n";
    for(auto [a,b,river]:plan.links) out<<"<path stroke='"<<(river ? "#649ba9" : "#f8eac6")
        <<"' stroke-width='"<<(river ? 4 : 2)<<"' d='M"<<u(a.x)<<" "<<u(a.z)<<"L"<<u(b.x)<<" "<<u(b.z)<<"'/>\n";
    out<<"<g font-family='sans-serif' font-size='14' font-weight='bold' fill='white' stroke='#263839' stroke-width='3' paint-order='stroke'>\n";
    for(auto& [name,s]:plan.sites) {
        int x=u(s.p.x),y=u(s.p.z);
        out<<"<circle cx='"<<x<<"' cy='"<<y<<"' r='"<<(s.type=="city" ? 7 : 4)<<"'/>"
            <<"<text x='"<<x+9<<"' y='"<<y+5<<"'>"<<name<<(s.type=="airfield" ? " Airfield" : "")<<"</text>\n";
    }
    out<<"<rect x='"<<u(plan.origin.x)-16<<"' y='"<<u(plan.origin.z)-16<<"' width='32' height='32' stroke='#ffab43' fill='none'/>"
        <<"<text x='36' y='52' font-size='28'>MERIDIA</text><text x='36' y='80'>NORTH UP / 200 m CONTOURS</text>"
        <<"<path d='M32 1000h128' stroke='white'/><text x='32' y='986'>4 km</text>"
        <<"<text x='32' y='1044'>ORANGE   Koivu sector          CREAM   Proposed routes          BLUE   Watercourses</text></g></svg>\n";
}
