#pragma once
#include "projectiles.hpp"
#include "rifle.hpp"
#include "contacts.hpp"
#include "score.hpp"
#include "actors.hpp"

namespace top::range {
// This fixture has one rifle. No occupied flight slot can be reused before expiry.
static_assert(Projectiles{}.rounds.size()*Rifle::interval>=Projectiles::lifetime);
struct RangeState {
    Player player;
    Rifle weapon;
    Inventory inventory;
    Result lastTransfer{};
    bool crateInReach(const World& world,const Sight& geometry) const {
        auto hit=Queries{world,geometry,actors.view()}.trace(player.camera(),player.look(),2.15f);
        return hit.distance>=0 && hit.surface==Surface::crate;
    }
    Projectiles flight;
    infantry::Actors actors;
    Score score;
    Contacts contacts;
    explicit RangeState(Batch* workers=nullptr) : actors(workers) {}
    bool operator==(const RangeState&) const = default;

    void fireStep(const World& world,const Sight& geometry,Input in) {
        Queries queries{world,geometry,actors.view()};
        if(auto shot=weapon.tick(player,in,inventory,queries)) flight.launch(shot->position,shot->velocity);
        flight.tick(queries,[&](const Hit& hit,Vec point,Vec velocity) {
            PersistentId soldierId=0;
            if(hit.body) {
                soldierId=actors.record(hit.body,point,velocity);
                if(!soldierId) throw std::logic_error("Invalid contact during flight step");
            }
            if(hit.surface==Surface::panel) score.record(point);
            contacts.add(point,hit.surface,soldierId,velocity);
        });
    }
    bool tick(const World& world,const Sight& geometry,Input in) {
        if(!actors.tick(world,player,in,(in.keys&jump) ? inventory.load(weapon.chambered,true)*.001f : 0)) return false;
        if(in.keys&reset) {
            weapon={};
            inventory={};
            lastTransfer={};
            flight={};
            score={};
            contacts.reset();
        } else {
            bool interrupt=in.fire || in.reload || in.selectRifle || in.selectOptics;
            if(in.cancelWork || interrupt) {
                inventory.work={};
                lastTransfer=Result::ok;
            } else if(inventory.work.active()) {
                const auto& t=inventory.work.transfer;
                bool crate=t.from==Store::crate || t.to==Store::crate;
                lastTransfer=inventory.advance(crate && crateInReach(world,geometry));
            }
            if(in.transfer.id!=-1 && !in.cancelWork) {
                bool busy=weapon.loading || interrupt;
                lastTransfer=busy ? Result::busy : inventory.move(in.transfer,crateInReach(world,geometry));
            }
            ++contacts.tick;
            fireStep(world,geometry,in);
        }
        return true;
    }
};
} // namespace top::range
