// loose_view.hpp and simulation.hpp use this file to advance shots and report their earliest contacts.
// It uses queries.hpp to compare terrain, body, vehicle and object intersections.
#pragma once
#include "queries.hpp"
#include "session_assets.hpp"
#include <array>
#include <stdexcept>

namespace top::range {
// Existing local shots must clear their own shooter. Only an explicitly
// incoming path can hit the player.
enum class RoundSource : std::uint8_t { player,incoming };
struct Round {
    Vec position{},velocity{};
    int ticks{};
    Ammo ammo=Ammo::ball;
    RoundSource source=RoundSource::player;
    unsigned profile{};
    bool operator==(const Round&) const = default;
};

// Presentation-only segment. Never pass it to collision or use it to spawn a bullet.
struct Streak {
    Vec tip,segment;
    unsigned profile{};
    float fade{};
};
struct Projectiles {
    static constexpr int lifetime=80;
    // Keep the usual slots stable. Reuse expired slots before growing on a burst.
    std::vector<Round> rounds=std::vector<Round>(7);
    std::size_t next{};
    bool operator==(const Projectiles&) const = default;

    void launch(Vec position,Vec velocity,Ammo ammo=Ammo::ball,RoundSource source=RoundSource::player,unsigned profile=0) {
        if(rounds[next].ticks) {
            auto free=std::find_if(rounds.begin(),rounds.end(),[](const Round& r){return !r.ticks;});
            next=size_t(free-rounds.begin());
            if(free==rounds.end()) rounds.emplace_back();
        }
        rounds[next]={position,velocity,lifetime,ammo,source,profile};
        next=(next+1)%rounds.size();
    }
    template<class Emit> void streaks(Emit emit) const {
        for(auto& r:rounds) if(r.ticks && r.ammo==Ammo::tracer) {
            const auto& e=assets().emitters.round(r.profile);
            int elapsed=lifetime-r.ticks-e.delay;
            if(!e.enabled || elapsed<0 || elapsed>=e.duration) continue;
            float shutter=std::min(e.shutter,elapsed*.01f);
            Vec segment=r.velocity*shutter+Vec{0,4.905f*shutter*shutter,0};
            emit(Streak{r.position,segment,r.profile,saturate((e.duration-elapsed)*8.f/e.duration)});
        }
    }
    template<class Resolve,class Intercept>
    void tick(const Queries& queries,Resolve resolve,Intercept intercept,int shooter=0) {
        for (auto& round:rounds) {
            if (!round.ticks) continue;
            Vec delta=round.velocity*.01f-Vec{0,.0004905f,0};
            round.velocity.y-=.0981f;
            float distance=std::sqrt(length2(delta.x,delta.z)+delta.y*delta.y);
            Vec dir=delta*(1/distance);
            auto hit=queries.trace(round.position,dir,distance,0,shooter,true);
            if(round.source==RoundSource::incoming && intercept(round.position,round.velocity,dir,hit.distance<0 ? distance : hit.distance)) {
                round.ticks=0;
            } else if(hit.distance>=0) {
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
