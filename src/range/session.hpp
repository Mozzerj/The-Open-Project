#pragma once
#include "replay.hpp"
#include "../fixed_step.hpp"

namespace top::range {
struct InteractionFocus {
    Hit hit{};
    Nearby nearby;
    Options choices;
    std::optional<Vec> anchor{};
    std::uint64_t version{};
    bool crate() const { return hit.distance>=0 && hit.surface==Surface::crate; }
};
class Simulation {
    const World& world_;
    const Sight& geometry_;
    RangeState state_;
    FixedStep clock_{std::chrono::milliseconds(10),8};
    ReplayTape tape_;
public:
    Simulation(const World& world,const Sight& geometry,Batch* workers=nullptr)
        : world_(world),geometry_(geometry),state_(workers,world.casualty) { state_.objects=world.initial; clock_.start(); }
    ObjectView objects() const { return state_.objects; }
    const Player& player() const { return state_.player; }
    const infantry::Actors& actors() const { return state_.actors; }
    const Rifle& weapon() const { return state_.weapon; }
    const Inventory& inventory() const { return state_.inventory; }
    const Projectiles& flight() const { return state_.flight; }
    InteractionFocus interactionFocus(bool browsing) const {
        InteractionFocus result;
        result.hit=state_.interactionHit(world_,geometry_);
        result.nearby=state_.loose(world_,geometry_).nearby();
        state_.focus(world_,result.hit,result.nearby);
        result.version=state_.inventory.revision;
        if(!browsing && (result.hit.object>=0 || player().gripping())) {
            int id=player().gripping() ? player().grasp.id : result.hit.object;
            auto& o=objects()[id];
            if(!player().gripping() && o.has(storage) && !o.owner) result.choices.add(Action::equipment);
            auto actions=objectOptions(objects(),inventory(),player(),id);
            if(o.has(storage) && !player().gripping()) {
                Vec contact=player().camera()+player().gaze()*result.hit.distance;
                if(std::abs(o.local(contact).x)<o.half.x-.01f) actions.size=0;
            }
            result.choices.target=actions.target;
            result.version=o.revision;
            for(int i=0;i<actions.size;++i) result.choices.add(actions.entries[i]);
            result.anchor=o.has(hinged) ? o.handle(o.local(player().camera()).z>=0 ? 1.f : -1.f)
                                        : o.center+Vec{0,o.half.y+.02f,0};
        } else if(!browsing) {
            result.choices=state_.options(world_,result.hit.body);
            if(result.crate() || result.nearby.hasSource() || !result.nearby.ids.empty())
                result.choices.add(Action::equipment);
        }
        return result;
    }
    const infantry::Patient& health() const { return state_.health; }
    Options selfOptions(Site site) const { return state_.selfOptions(world_,site); }
    const Care& care() const { return state_.care; }
    Nearby nearby() const { return interactionFocus(true).nearby; }
    Result lastTransfer() const { return state_.lastTransfer; }
    bool crateInReach() const { return state_.crateInReach(world_,geometry_); }
    ContactView contacts() const { return state_.contacts.view(); }
    const Score& score() const { return state_.score; }
    auto ticks() const { return clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input) {
        return clock_.pump(elapsed,[&](auto) {
            if(input.keys&reset) tape_.beforeReset(state_.contacts,state_.actors,state_.health);
            if(!state_.tick(world_,geometry_,input)) return false;
            tape_.record(input,state_);
            input.toggleFreeze=input.toggleInfantry=false;
            input.selectRifle=input.selectOptics=input.fire=input.reload=false;
            input.transfer={};
            input.use={};
            input.testInjury=false;
            input.cancelWork=false;
            input.mx=input.my=input.fine=input.stanceSteps=0;
            input.vReleased=input.traverse=false;
            input.keys &= ~(jump|reset);
            return true;
        });
    }
    bool verify() {
        return clock_.stop() && tape_.verify(world_,geometry_,state_,ticks());
    }
};
} // namespace top::range
