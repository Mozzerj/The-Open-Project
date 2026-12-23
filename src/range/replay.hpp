#pragma once
#include "simulation.hpp"

namespace top::range {
// Diagnostic only. Runs share identical accepted input. Keep one copy of
// retired contacts so resets cannot hide a mismatch during verification.
class ReplayTape {
    struct Run {
        Input input;
        int ticks{};
        Player end{};
        Rifle weapon{};
        Inventory inventory{};
        Result transfer{};
        Projectiles flight{};
        infantry::ActorSnapshot actors{};
        std::size_t contacts{};
        int points{};
    };
    std::vector<Run> runs;
    std::vector<Impact> retired;
public:
    void beforeReset(const Contacts& log) {
        retired.insert(retired.end(),log.entries.begin(),log.entries.end());
    }
    void record(Input input,const RangeState& state) {
        if(runs.empty() || runs.back().input!=input || runs.back().ticks>=60000)
            runs.push_back({input});
        auto& run=runs.back();
        ++run.ticks;
        run.end=state.player;
        run.weapon=state.weapon;
        run.inventory=state.inventory;
        run.transfer=state.lastTransfer;
        run.flight=state.flight;
        run.actors=state.actors.snapshot();
        run.contacts=state.contacts.entries.size();
        run.points=state.score.total;
    }
    bool verify(const World& world,const Sight& geometry,const RangeState& finalState,
                std::int64_t ticks) const {
        RangeState replay;
        std::span<const Impact> remaining=retired;
        std::int64_t n=0;
        for(const auto& r:runs) {
            for(int i=0;i<r.ticks;++i) {
                if(r.input.keys&reset) {
                    const auto& hits=replay.contacts.entries;
                    if(hits.size()>remaining.size() ||
                       !std::equal(hits.begin(),hits.end(),remaining.begin())) return false;
                    remaining=remaining.subspan(hits.size());
                }
                if(!replay.tick(world,geometry,r.input)) return false;
                ++n;
            }
            if(replay.inventory!=r.inventory || replay.lastTransfer!=r.transfer ||
               replay.player!=r.end || replay.weapon!=r.weapon || replay.flight!=r.flight ||
               replay.actors.snapshot()!=r.actors || replay.contacts.entries.size()!=r.contacts ||
               replay.score.total!=r.points) return false;
        }
        return remaining.empty() && n==ticks && replay==finalState;
    }
};
} // namespace top::range
