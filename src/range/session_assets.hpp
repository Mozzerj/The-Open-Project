#pragma once
#include <string>
#include <map>
#include <array>
#include <vector>

namespace top::range {
// The bootstrap binds these once before any scene or worker exists. A
// new session gets a fresh process, including all static render caches.
struct SessionAssets {
    std::string terrain="assets/terrain.rgb",trees="assets/trees/",survey="assets/maps/meridia.map";
    std::string vehicle="assets/vehicles/btr80.mesh";
    float density=.72f,scale=1,channel=68;
    unsigned seed=417;
    std::map<int,std::string> gear;
    std::array<std::string,4> panels{"upper","step","hatch","visor"};
    std::array<std::string,10> seats{};
    struct Block { float x,y,z,w,h,d; unsigned colour; };
    std::vector<Block> blocks;
};
inline SessionAssets resources;
}
