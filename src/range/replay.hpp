// session.hpp uses this file to verify recorded commands against an independent simulation.
// It uses simulation.hpp to advance authoritative gameplay and publish contacts in tick order.
#pragma once
#include "simulation.hpp"

namespace top::range {
// Diagnostic only. Runs share identical accepted input. Keep one copy of
// retired contacts so resets cannot hide a mismatch during verification.
class ReplayTape {
    struct RecordedOrder {
        PersistentId id;
        Input intent;
        bool operator==(const RecordedOrder&) const = default;
    };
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
        std::string objective{};
        Objects objects{};
        Rescues rescues{};
        Truck truck{};
        std::vector<Truck> others{};
        unsigned soilRevision{};
        std::vector<RecordedOrder> orders{};
    };
    // About 360 MiB at the measured alternating grid cost. Retain the start
    // state for verification. Abort the diagnostic rather than evicting inputs.
    static constexpr std::size_t maxRuns=65536;
    std::vector<Run> runs;
    // Identical equipment is shared by consecutive input runs. Timed
    // handling progress stays in each run, even when no item moved.
    std::vector<Equipment> snapshots;
    ContactReader evidence;
    std::vector<Impact> retired;
    // A reset must not erase evidence of a divergent wound or fall.
    std::vector<infantry::MedicalRoster> retiredMedical;
    std::vector<infantry::Patient> retiredPlayer;
public:
    void beforeReset(const infantry::Actors& actors,const infantry::Patient& health) {
        if(retiredPlayer.size()>=maxRuns) throw std::runtime_error("Diagnostic reset history full");
        retiredPlayer.push_back(health);
        retiredMedical.push_back(actors.medical());

    }
    void record(Input input,const RangeState& state,std::span<const infantry::MotionOrder> orders={}) {
        // Handles cannot cross a world boundary. Store the persistent identity
        // of accepted actors and resolve it in the replay's own directory.
        std::vector<RecordedOrder> commands;
        for(auto& order:orders)
            if(auto id=state.actors.identity(order.target)) commands.push_back({id,order.intent});
        if(runs.empty() || runs.back().input!=input || runs.back().ticks>=60000 || runs.back().orders!=commands) {
            if(runs.size()>=maxRuns)
                throw std::runtime_error("Diagnostic replay full. Repeat with a shorter session.");
            runs.push_back({input});
            runs.back().orders=std::move(commands);
        }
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
        auto hits=evidence.read(state.contacts.view());
        if(evidence.missed() || retired.size()+hits.size()>1048576)
            throw std::runtime_error("Diagnostic impact history full or incomplete");
        retired.insert(retired.end(),hits.begin(),hits.end());
        run.contacts=state.contacts.total();
        run.points=state.score.total;
        run.objects=state.objects;
        run.rescues=state.rescues;
        run.objective=state.script.objective;
        run.truck=state.vehicles.truck;
        run.others=state.vehicles.others;
        run.soilRevision=state.soil.revision;
    }
    bool verify(const World& world,const Sight& geometry,const RangeState& finalState,
                std::int64_t ticks) const {
        RangeState replay(nullptr,world.casualty);
        replay.initialise(world);
        ContactReader check;
        std::span<const Impact> remaining=retired;
        std::size_t resets=0;
        std::int64_t n=0;
        for(const auto& r:runs) {
            for(int i=0;i<r.ticks;++i) {
                if(r.input.keys&reset) {
                    if(resets>=retiredMedical.size() || retiredPlayer[resets]!=replay.health || retiredMedical[resets++]!=replay.actors.medical())
                        return false;

                }
                std::vector<infantry::MotionOrder> orders;
                for(auto& o:r.orders) orders.push_back({replay.actors.handle(o.id),o.intent});
                if(!replay.tick(world,geometry,r.input,orders)) return false;
                auto hits=check.read(replay.contacts.view());
                if(check.missed() || hits.size()>remaining.size() ||
                   !std::equal(hits.begin(),hits.end(),remaining.begin())) return false;
                remaining=remaining.subspan(hits.size());
                ++n;
            }
            if(snapshots[r.stock]!=replay.inventory || replay.inventory.revision!=r.version ||
               replay.inventory.work!=r.work || replay.lastTransfer!=r.transfer || replay.care!=r.care ||
               replay.player!=r.end || replay.weapon!=r.weapon || replay.flight!=r.flight ||
               replay.actors.snapshot()!=r.actors || replay.contacts.total()!=r.contacts ||
               replay.script.objective!=r.objective || replay.soil.revision!=r.soilRevision || replay.vehicles.truck!=r.truck || replay.vehicles.others!=r.others || replay.rescues!=r.rescues || replay.objects!=r.objects || replay.score.total!=r.points) return false;
        }
        return resets==retiredMedical.size() && remaining.empty() && n==ticks && replay==finalState;
    }
};
} // namespace top::range
