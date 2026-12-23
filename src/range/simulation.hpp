#pragma once
#include "projectiles.hpp"
#include "rifle.hpp"
#include "ground_items.hpp"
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
    GroundItems loose(const World& world,const Sight& geometry) const {
        return {player,inventory,{world,geometry,actors.view()}};
    }
    Projectiles flight;
    infantry::Actors actors;
    Score score;
    Contacts contacts;
    explicit RangeState(Batch* workers=nullptr) : actors(workers) {}
    bool operator==(const RangeState&) const = default;

    void fireStep(const World& world,const Sight& geometry,Input in) {
        Queries queries{world,geometry,actors.view()};
        std::optional<Vec> drop;
        if(weapon.discard && weapon.loading==Rifle::removeAt+1)
            drop=loose(world,geometry).place(inventory.seated());
        if(auto shot=weapon.tick(player,in,inventory,queries,drop))
            flight.launch(shot->position,shot->velocity,shot->ammo);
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
        if(!inventory.hasRifle()) in.selectRifle=false;
        if(!inventory.hasFinder()) {
            in.selectOptics=false;
            if(!player.armed && !in.selectRifle) in.observing=false;
        }
        if(!actors.tick(world,player,in,(in.keys&jump) ? inventory.load(true)*.001f : 0)) return false;
        if(in.keys&reset) {
            weapon={};
            inventory.resetStock();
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
                bool crate=inventory.parent(t.from)==Store::crate || inventory.parent(t.to)==Store::crate;
                GroundAccess access;
                if(inventory.work.ticks==1) access=loose(world,geometry).access(t);
                lastTransfer=inventory.advance(crate && inventory.work.ticks==1 && crateInReach(world,geometry),access);
            }
            if(in.transfer.id!=-1 && !in.cancelWork) {
                bool busy=weapon.loading || interrupt;
                auto t=in.transfer;
                if(busy || inventory.work.active()) lastTransfer=Result::busy;
                else if(!inventory.current(t)) lastTransfer=Result::stale;
                else if(t.to==Store::well && t.target==Inventory::none) {
                    bool valid=inventory.magazine(t.id) && inventory.where(t.id)==t.from;
                    if(valid && weapon.startReload(inventory,t.id)) {
                        player.armed=true;
                        player.observing=false;
                        lastTransfer=Result::ok;
                        in.reload=false;
                    } else lastTransfer=Result::incompatible;
                } else {
                    lastTransfer=inventory.move(t,crateInReach(world,geometry),loose(world,geometry).access(t));
                    if(lastTransfer==Result::ok && t.to==Store::primary) {
                        player.armed=true;
                        player.observing=false;
                    }
                }
            }
            if(!inventory.hasRifle()) player.armed=false;
            if(!inventory.hasFinder()) player.observing=false;
            ++contacts.tick;
            fireStep(world,geometry,in);
        }
        return true;
    }
};
} // namespace top::range
