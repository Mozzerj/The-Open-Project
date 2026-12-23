#pragma once
#include "player.hpp"
#include <span>
#include "mesh.hpp"
#include "score.hpp"

namespace top::range {
enum class ParticleRecipe { dust, sparks, blast };
struct ParticleBatch {
    Vec point;
    float seed,age;
    ParticleRecipe recipe;
    int count;
    Vec outward{};
};
struct Light { Vec point; float intensity; };
struct EffectFrame {
    std::vector<ParticleBatch> particles;
    std::vector<Light> lights;
};

struct WeaponView {
    int ammo,reserve,shots;
    float reload,flash;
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
};
} // namespace top::range
