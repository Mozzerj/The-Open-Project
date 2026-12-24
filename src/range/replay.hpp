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
        std::size_t stock{};
        std::uint64_t version{};
        InventoryAction work{};
        Result transfer{};
        Care care{};
        Projectiles flight{};
        infantry::ActorSnapshot actors{};
        std::size_t contacts{};
        int points{};
        Objects objects{};
        Rescues rescues{};
    };
    std::vector<Run> runs;
    // Identical equipment is shared by consecutive input runs. Timed
    // handling progress stays in each run, even when no item moved.
    std::vector<Equipment> snapshots;
    std::vector<Impact> retired;
    // A reset must not erase evidence of a divergent wound or fall.
    std::vector<infantry::MedicalRoster> retiredMedical;
    std::vector<infantry::Patient> retiredPlayer;
public:
    void beforeReset(const Contacts& log,const infantry::Actors& actors,const infantry::Patient& health) {
        retiredPlayer.push_back(health);
        retiredMedical.push_back(actors.medical());
        retired.insert(retired.end(),log.entries.begin(),log.entries.end());
    }
    void record(Input input,const RangeState& state) {
        if(runs.empty() || runs.back().input!=input || runs.back().ticks>=60000)
            runs.push_back({input});
        auto& run=runs.back();
        ++run.ticks;
        run.end=state.player;
        run.weapon=state.weapon;
        if(snapshots.empty() || snapshots.back()!=state.inventory)
            snapshots.push_back(state.inventory);
        run.stock=snapshots.size()-1;
        run.version=state.inventory.revision;
        run.work=state.inventory.work;
        run.transfer=state.lastTransfer;
        run.care=state.care;
        run.flight=state.flight;
        run.actors=state.actors.snapshot();
        run.contacts=state.contacts.entries.size();
        run.points=state.score.total;
        run.objects=state.objects;
        run.rescues=state.rescues;
    }
    bool verify(const World& world,const Sight& geometry,const RangeState& finalState,
                std::int64_t ticks) const {
        RangeState replay(nullptr,world.casualty);
        replay.objects=world.initial;
        std::span<const Impact> remaining=retired;
        std::size_t resets=0;
        std::int64_t n=0;
        for(const auto& r:runs) {
            for(int i=0;i<r.ticks;++i) {
                if(r.input.keys&reset) {
                    if(resets>=retiredMedical.size() || retiredPlayer[resets]!=replay.health || retiredMedical[resets++]!=replay.actors.medical())
                        return false;
                    const auto& hits=replay.contacts.entries;
                    if(hits.size()>remaining.size() ||
                       !std::equal(hits.begin(),hits.end(),remaining.begin())) return false;
                    remaining=remaining.subspan(hits.size());
                }
                if(!replay.tick(world,geometry,r.input)) return false;
                ++n;
            }
            if(snapshots[r.stock]!=replay.inventory || replay.inventory.revision!=r.version ||
               replay.inventory.work!=r.work || replay.lastTransfer!=r.transfer || replay.care!=r.care ||
               replay.player!=r.end || replay.weapon!=r.weapon || replay.flight!=r.flight ||
               replay.actors.snapshot()!=r.actors || replay.contacts.entries.size()!=r.contacts ||
               replay.rescues!=r.rescues || replay.objects!=r.objects || replay.score.total!=r.points) return false;
        }
        return resets==retiredMedical.size() && remaining.empty() && n==ticks && replay==finalState;
    }
};
} // namespace top::range
