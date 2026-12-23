#pragma once
#include "projectiles.hpp"
#include "rifle.hpp"
#include "contacts.hpp"
#include "score.hpp"

namespace top::range {
// This fixture has one rifle. No occupied flight slot can be reused before expiry.
static_assert(Projectiles{}.rounds.size()*Rifle::interval>=Projectiles::lifetime);
struct RangeState {
    Player player;
    Rifle weapon;
    Projectiles flight;
    infantry::Depot depot;
    Score score;
    Contacts contacts;
    bool operator==(const RangeState&) const = default;

    void fireStep(const World& world,const Sight& geometry,Input in) {
        Queries queries{world,geometry,&depot};
        if(auto shot=weapon.tick(player,in,queries)) flight.launch(shot->position,shot->velocity);
        flight.tick(queries,[&](const Hit& hit,Vec point,Vec velocity) {
            int soldierId=0;
            if(hit.body.index>=0) {
                auto& soldier=depot.units[hit.body.index];
                soldier.record(hit.body,point,velocity);
                soldierId=soldier.id;
            }
            if(hit.surface==Surface::panel) score.record(point);
            contacts.add(point,hit.surface,soldierId);
        });
    }
    bool tick(const World& world,const Sight& geometry,Input in) {
        if(!depot.tick(world,player,in)) return false;
        if(in.keys&reset) {
            weapon={};
            flight={};
            score={};
            contacts.reset();
        } else {
            ++contacts.tick;
            fireStep(world,geometry,in);
        }
        return true;
    }
};
} // namespace top::range
