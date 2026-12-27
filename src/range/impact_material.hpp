// Contact producers identify the exposed layer once. The session catalogue
// maps each role to an inherited response shared by graphics and spatial audio.
#pragma once
#include "animation.hpp"
#include <string_view>
namespace top::range {
enum class Skin : unsigned char { automatic,steel,aluminium,painted,concrete,brick,plaster,wood,glass,
    rubber,fabric,plastic,rock,gravel,sand,soil,mud,snow,ice,water,vegetation };
inline constexpr std::string_view skinNames[]{"automatic","steel","aluminium","painted","concrete",
    "brick","plaster","wood","glass","rubber","fabric","plastic","rock","gravel","sand","soil","mud",
    "snow","ice","water","vegetation"};
struct Reaction {
    Vec tint{.37f,.27f,.17f};
    float cloud=.24f,chip=.022f,stretch=1,bounce=.22f,speed=3,mark=.032f,gain=.78f,pitch=1;
    bool sparks{},ring{};
};
struct Reactions {
    std::array<Reaction,std::size(skinNames)> rows{};
    int chips=6,clouds=10;
    int lifetime=90,capacity=1024,cellLimit=32;
    float snow=4,ice=2,water=3,mud=.78f;
    Reactions() {
        auto& metal=rows[int(Skin::steel)];
        metal.sparks=metal.ring=true;
        metal.cloud=metal.chip=0;
    }
};
}
