#pragma once
#include "player.hpp"
#include <span>
#include "mesh.hpp"
#include "score.hpp"

namespace top::range {
enum class ParticleKind { dust=1, smoke, spray, clod, flash, spark, mark, soil };
// One immutable instance per live particle, shared by both projections.
struct ParticleSprite {
    Vec point,variation,velocity;
    Vec extent; // half width, half height, opacity
    Vec style;  // material, age in seconds, soft depth flag
    bool operator==(const ParticleSprite&) const = default;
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

// Borrowed from one presentation instance through the synchronous draw.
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
    bool interact{};
};
} // namespace top::range
