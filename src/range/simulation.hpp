#pragma once
#include "projectiles.hpp"
#include "rifle.hpp"
#include "ground_items.hpp"
#include "contacts.hpp"
#include "score.hpp"
#include "actors.hpp"

namespace top::range {
// All player rifles share the handling cooldown. No occupied flight slot can be reused before expiry.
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
    void focus(const World& world,const Sight& geometry,Nearby& nearby) const {
        auto view=actors.view();
        auto hit=Queries{world,geometry,view}.trace(player.camera(),player.look(),2.15f);
        if(!hit.body) return;
        for(auto& body:view.bodies) if(body.handle==hit.body.target) {
            auto permission=world.equipment(body.subject);
            if(permission==Access::full) nearby.soldier=body.host;
            if(permission==Access::backpack) nearby.sharedPack=body.kit.bag;
            return;
        }
    }
    bool touchesSoldier(Transfer t) const {
        return inventory.parent(t.from).host<Store::supply || inventory.parent(t.to).host<Store::supply;
    }
    GroundAccess accessFor(const World& world,const Sight& geometry,Transfer t) const {
        auto access=loose(world,geometry).access(t);
        if(touchesSoldier(t))
            focus(world,geometry,access.nearby);
        return access;
    }
    GroundItems loose(const World& world,const Sight& geometry) const {
        return {player,inventory,{world,geometry,actors.view()}};
    }
    Projectiles flight;
    infantry::Actors actors;
    Score score;
    Contacts contacts;
    explicit RangeState(Batch* workers=nullptr,bool casualty=false) : inventory(casualty),actors(workers,casualty,inventory) {}
    bool operator==(const RangeState&) const = default;

    void fireStep(const World& world,const Sight& geometry,Input in) {
        Queries queries{world,geometry,actors.view()};
        std::optional<Vec> drop;
        if(weapon.discard && weapon.loading==Rifle::removeAt+1)
            drop=loose(world,geometry).place(inventory.seated());
        if(auto shot=weapon.tick(player,in,inventory,queries,drop))
            flight.launch(shot->position,shot->velocity,shot->ammo);
        flight.tick(queries,[&](const Hit& hit,Vec point,Vec velocity,Vec dir) {
            PersistentId soldierId=0;
            if(hit.body) {
                float cover=geometry.trace(point,dir,2.f);
                soldierId=actors.record(hit.body,point,velocity,contacts.tick,dir,cover<0 ? 2.f : cover);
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
        if(in.keys&~validKeys) return false;
        if(in.keys&reset) inventory.resetStock(world.casualty);
        if(!actors.tick(world,player,in,(in.keys&jump) ? inventory.load(true)*.001f : 0,&inventory)) return false;
        if(in.keys&reset) {
            weapon={};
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
                // A moving soldier or a box left behind can become inaccessible
                // between two rounds. Recheck both endpoints while in use.
                bool monitor=touchesSoldier(t) || t.target>=0;
                bool checkNow=monitor || inventory.work.ticks==1;
                if(checkNow) access=accessFor(world,geometry,t);
                bool reachable=crate && checkNow && crateInReach(world,geometry);
                auto status=monitor ? inventory.check(t,reachable,access.nearby) : Result::ok;
                if(status!=Result::ok) {
                    lastTransfer=status;
                    inventory.work={};
                } else lastTransfer=inventory.advance(reachable,access);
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
                    lastTransfer=inventory.move(t,crateInReach(world,geometry),accessFor(world,geometry,t));
                    if(lastTransfer==Result::ok && (t.from.host<Store::supply || t.to.host<Store::supply))
                        actors.refresh(inventory);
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
