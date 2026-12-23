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
    Projectiles flight;
    infantry::Actors actors;
    Score score;
    Contacts contacts;
    explicit RangeState(Batch* workers=nullptr) : actors(workers) {}
    bool operator==(const RangeState&) const = default;

    void fireStep(const World& world,const Sight& geometry,Input in) {
        Queries queries{world,geometry,actors.view()};
        if(auto shot=weapon.tick(player,in,queries)) flight.launch(shot->position,shot->velocity);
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
        if(!actors.tick(world,player,in)) return false;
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
