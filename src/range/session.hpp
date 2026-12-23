#pragma once
#include "simulation.hpp"
#include "../fixed_step.hpp"

namespace top::range {
// A run stores the last state for an uninterrupted sequence of equal inputs.
// Contact payloads remain in the world and are compared on final verification.
class Simulation {
    struct Run {
        Input input;
        int ticks{};
        Player end{};
        Rifle weapon{};
        Projectiles flight{};
        infantry::ActorSnapshot actors{};
        std::size_t contacts{};
    };
    const World& world_;
    const Sight& geometry_;
    RangeState state_;
    FixedStep clock_{std::chrono::milliseconds(10),8};
    std::vector<Run> tape_;
public:
    Simulation(const World& world,const Sight& geometry,Batch* workers=nullptr)
        : world_(world),geometry_(geometry),state_(workers) { clock_.start(); }
    const Player& player() const { return state_.player; }
    const infantry::Actors& actors() const { return state_.actors; }
    const Rifle& weapon() const { return state_.weapon; }
    const Contacts& contacts() const { return state_.contacts; }
    const Score& score() const { return state_.score; }
    auto ticks() const { return clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input) {
        return clock_.pump(elapsed,[&](auto) {
            if (!state_.tick(world_,geometry_,input)) return false;
            if (tape_.empty() || tape_.back().input!=input || tape_.back().ticks>=60000)
                tape_.push_back({input});
            auto& run=tape_.back();
            ++run.ticks;
            run.end=player();
            run.weapon=weapon();
            run.flight=state_.flight;
            run.actors=actors().snapshot();
            run.contacts=contacts().entries.size();
            input.toggleFreeze=input.toggleInfantry=false;
            input.selectRifle=input.selectOptics=input.fire=input.reload=false;
            input.mx=input.my=0;
            input.keys &= ~(jump|reset);
            return true;
        });
    }
    bool verify() {
        if (!clock_.stop()) return false;
        RangeState replay;
        std::int64_t n=0;
        for (const auto& r:tape_) {
            for (int i=0;i<r.ticks;++i) {
                if (!replay.tick(world_,geometry_,r.input)) return false;
                ++n;
            }
            if(replay.player!=r.end || replay.weapon!=r.weapon || replay.flight!=r.flight ||
               replay.actors.snapshot()!=r.actors || replay.contacts.entries.size()!=r.contacts) return false;
        }
        return n==ticks() && replay==state_;
    }
};
} // namespace top::range
