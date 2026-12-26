// particles.hpp and smoke.hpp use this file to describe a rendered frame independently of the graphics backend.
// Mesh references and SoilView spans let both renderers borrow geometry without copying it.
#pragma once
#include "player.hpp"
#include <span>
#include "mesh.hpp"
#include "landscape.hpp"
#include "score.hpp"
#include "soil_view.hpp"

namespace top::range {
enum class ParticleKind { dust=1, smoke, spray, clod, flash, spark, mark, soil };
// One immutable instance per live particle, shared by both projections.
struct ParticleSprite {
    Vec point,variation,velocity;
    Vec extent; // half width, half height, opacity
    Vec style;  // material, age in seconds, soft depth flag
    bool operator==(const ParticleSprite&) const = default;
};
// Keep fragment uniforms within the GL 3.3 minimum alongside target hits.
// Reserve three vectors per pair in the same order in both graphics backends.
struct Headlamps {
    static constexpr int capacity=32;
    std::array<Vec,3*capacity> vectors{};
    int count{};
    void add(const Truck& vehicle) {
        if(!vehicle.running || count==capacity) return;
        const auto& f=vehicle.body.pose;
        auto l=vehicle.spec().lamp;
        vectors[3*count]=f.point({-l.x,l.y,l.z});
        vectors[3*count+1]=f.point(l);
        vectors[3*count+2]=infantry::unit(f.z-f.y*.095f);
        ++count;
    }
};
struct Light { Vec point; float intensity; };
struct EffectFrame {
    std::vector<ParticleSprite> particles;
    bool soft{};
    Vec flow{};
    std::vector<Light> lights;
};

struct WeaponView {
    int ammo,reserve,shots;
    float reload,flash;
    bool showMagazine=true;
    Fittings fittings{};
};

// Mission lighting sampled at the completed simulation tick. Solar hours
// use an idealised equinox path, independent of camera and frame rate.
struct Lighting {
    float hour=12;
    float exposure=1;
    float azimuth{};
    // Two 12-bit samples per exact integer float keep the shared fragment
    // uniform block small. These are presentation samples, never contacts.
    Vec weatherMap{},waves{0,1,0};
    std::array<Vec,24> seasons{};
    void conditions(const Weather& weather) {
        if(!weather.layout) return;
        auto& m=*weather.layout;
        double t=double(weather.step)/Weather::perHour;
        float span=12+m.daySwing*float(m.clock.season(t,m.peakDay));
        float offset=hour-12;
        float duration=std::abs(offset)<=span*.5f ? 12*std::abs(offset)/span :
            6+12*(std::abs(offset)-span*.5f)/(24-span);
        hour=12+std::copysign(duration,offset);
        weatherMap={m.originX,m.originZ,6/m.half};
        auto code=[&](int i) {
            int x=(2*(i%12)+1)*m.side/24,z=(2*(i/12)+1)*m.side/24;
            auto& w=weather.cells[z*m.side+x];
            auto nibble=[](float v){return int(saturate(v)*15+.5f);};
            int wet=nibble(w.soil/m.capacity);
            int cover=nibble(w.snow*m.snowRatio/90);
            int pool=int(saturate(std::max(w.pond,w.ice)/12)*7+.5f)+(w.ice>w.pond ? 8 : 0);
            return wet+16*cover+256*pool;
        };
        auto pair=[&](int i){return float(code(i)+4096*code(i+1));};
        for(int i=0;i<24;++i) seasons[i]={pair(6*i),pair(6*i+2),pair(6*i+4)};
    }
    Vec sunlight() const {
        float a=(hour-12)*infantry::pi/12;
        Vec s=infantry::unit(Vec{-.74f,.68f,.38f}*std::cos(a)+Vec{-.38f,0,-.74f}*std::sin(a));
        float c=std::cos(azimuth),r=std::sin(azimuth);
        return {c*s.x+r*s.z,s.y,c*s.z-r*s.x};
    }
};
// Borrowed from one presentation instance through the synchronous draw.
struct RigidDraw { const Mesh* mesh; infantry::Frame pose; };
struct RenderFrame {
    const Player& player;
    WeaponView gun;
    const Score& score;
    bool pip,review;
    float bearing,distance;
    std::span<const infantry::BodyVertex> actors,local;
    std::uint64_t actorRevision;
    int lowerCount;
    const EffectFrame& fx;
    Lighting lighting{};
    Headlamps lamps{};
    std::span<const RigidDraw> rigid{};
    std::span<const SoilView::Section> soil{};
    unsigned modelVersion{};
    const island::Pages* scenery{};
    unsigned pending{};
    const island::Understory* understory{};
    const Soil* marks{};
    uint64_t coverRevision{};
};
} // namespace top::range
