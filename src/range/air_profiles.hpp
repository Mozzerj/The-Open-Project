// Public package compiler resolves these units once per session. Simulation,
// scripts and presentation read the same immutable profiles.
#pragma once
#include "impact_material.hpp"
#include <vector>
namespace top::range {
enum class Medium : unsigned char { smoke,dust,soot,fire };
struct Aerosol {
    Vec tint{.62f,.63f,.64f};
    float radius=.45f,growth=.45f,wind=.7f,rise=.15f,decay=.23f,opacity=2,noise=.3f;
};
struct Release {
    Vec point;
    Medium kind{};
    int tick{},duration{};
};
struct AirProfiles {
    bool enabled=false,spread=false,wide=false;
    Aerosol media[3];
    float visible=1,infrared=.35f,laser=1.1f,cutoff=.03f;
    float fuel=24,burn=1,heat=1,cool=.24f,injury=.07f,inhalation=.013f;
    float ignition=2,distance=2,wet=.72f;
    float melt=4;
    std::array<bool,std::size(skinNames)> fuels{};
    float size=.8f,power=3,haze=.7f;
    Vec flame{1,.26f,.031f};
    int embers=3,interval=30;
    std::vector<Release> releases;
};
}
