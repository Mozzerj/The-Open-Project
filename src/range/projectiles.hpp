#pragma once
#include "queries.hpp"
#include <array>
#include <stdexcept>

namespace top::range {
struct Round {
    Vec position{},velocity{};
    int ticks{};
    Ammo ammo=Ammo::ball;
    bool operator==(const Round&) const = default;
};

struct Projectiles {
    static constexpr int lifetime=80;
    std::array<Round,7> rounds{};
    std::size_t next{};
    bool operator==(const Projectiles&) const = default;

    void launch(Vec position,Vec velocity,Ammo ammo=Ammo::ball) {
        if(rounds[next].ticks) throw std::logic_error("Occupied projectile slot");
        rounds[next]={position,velocity,lifetime,ammo};
        next=(next+1)%rounds.size();
    }
    template<class Resolve>
    void tick(const Queries& queries,Resolve resolve) {
        for (auto& round:rounds) {
            if (!round.ticks) continue;
            Vec delta=round.velocity*.01f-Vec{0,.0004905f,0};
            round.velocity.y-=.0981f;
            float distance=std::sqrt(length2(delta.x,delta.z)+delta.y*delta.y);
            Vec dir=delta*(1/distance);
            auto hit=queries.trace(round.position,dir,distance);
            if(hit.distance>=0) {
                resolve(hit,round.position+dir*hit.distance,round.velocity,dir);
                round.ticks=0;
            } else {
                round.position=round.position+delta;
                --round.ticks;
            }
        }
    }
};
} // namespace top::range
