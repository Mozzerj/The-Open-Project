#pragma once
#include "replay.hpp"
#include "../fixed_step.hpp"

namespace top::range {
class Simulation {
    const World& world_;
    const Sight& geometry_;
    RangeState state_;
    FixedStep clock_{std::chrono::milliseconds(10),8};
    ReplayTape tape_;
public:
    Simulation(const World& world,const Sight& geometry,Batch* workers=nullptr)
        : world_(world),geometry_(geometry),state_(workers,world.casualty) { clock_.start(); }
    const Player& player() const { return state_.player; }
    const infantry::Actors& actors() const { return state_.actors; }
    const Rifle& weapon() const { return state_.weapon; }
    const Inventory& inventory() const { return state_.inventory; }
    const Projectiles& flight() const { return state_.flight; }
    Options options() const { return state_.options(world_,geometry_); }
    const Care& care() const { return state_.care; }
    Nearby nearby() const {
        auto result=state_.loose(world_,geometry_).nearby();
        state_.focus(world_,geometry_,result);
        return result;
    }
    Result lastTransfer() const { return state_.lastTransfer; }
    bool crateInReach() const { return state_.crateInReach(world_,geometry_); }
    ContactView contacts() const { return state_.contacts.view(); }
    const Score& score() const { return state_.score; }
    auto ticks() const { return clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input) {
        return clock_.pump(elapsed,[&](auto) {
            if(input.keys&reset) tape_.beforeReset(state_.contacts,state_.actors);
            if(!state_.tick(world_,geometry_,input)) return false;
            tape_.record(input,state_);
            input.toggleFreeze=input.toggleInfantry=false;
            input.selectRifle=input.selectOptics=input.fire=input.reload=false;
            input.transfer={};
            input.use={};
            input.cancelWork=false;
            input.mx=input.my=0;
            input.keys &= ~(jump|reset);
            return true;
        });
    }
    bool verify() {
        return clock_.stop() && tape_.verify(world_,geometry_,state_,ticks());
    }
};
} // namespace top::range
