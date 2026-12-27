// A roster slot owns its ongoing actions across controller changes. The
// authority borrows these fields while the roster owns movement and health.
#pragma once
#include "projectiles.hpp"
#include "rifle.hpp"
#include "care.hpp"

namespace top::range {
struct RangeState;
struct Participant {
    bool connected{},settling{};
    bool operator==(const Participant&) const=default;
    Input intent{};
    Rifle weapon;
    Projectiles flight;
    InventoryAction work;
    Care care;
    Result result{};
    void interrupt() {
        if(work.active() || care.active() || weapon.loading) result=Result::busy;
        work={};
        care={};
        weapon.loading=weapon.fetching=0;
        weapon.incoming=Inventory::none;
        weapon.discard=false;
    }
    // Client packets address their own sockets as player. Nested containers
    // and loose objects already have canonical IDs.
    static void perspective(Input& in,int host) {
        auto map=[host](int& id) {
            if(id==host) id=Store::player;
            else if(id==Store::player) id=host;
        };
        for(auto* slot:{&in.transfer.from,&in.transfer.to})
            if(slot->slot!=Store::none && slot->slot!=Store::ground && !weaponSlot(*slot)) map(slot->host);
        if(in.use.action!=Action::none) map(in.use.target.host);
    }
    void act(RangeState& s,const World& world,const Sight& geometry,int id,Input input,bool present);
    bool pending() const {
        return care.active() || care.reportTicks || work.active() || weapon.loading || weapon.cooldown || weapon.cycling || weapon.reportTicks || weapon.burst ||
            std::any_of(flight.rounds.begin(),flight.rounds.end(),[](const auto& r){return r.ticks!=0;});
    }
};
}
