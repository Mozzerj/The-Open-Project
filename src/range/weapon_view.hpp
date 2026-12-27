// client.hpp and range.cpp use this file to derive visible weapon status and sound counters from gameplay.
// It uses frame.hpp to describe a rendered frame independently of the graphics backend.
#pragma once
#include "frame.hpp"
#include "range_cues.hpp"
#include "rifle.hpp"

namespace top::range {
inline WeaponSounds weaponSounds(const Rifle& weapon,Fittings parts={}) {
    return {weapon.shots,weapon.emptyClicks,weapon.removals,weapon.insertions,parts.muzzle()};
}

inline WeaponView weaponView(const Rifle& gun,const Inventory& kit) {
    auto parts=kit.fittings();
    if(kit.selection(kit.primary()).backup)parts.reflex=false;
    return {gun.ammo(kit),kit.carried(),gun.shots,float(gun.loading)/gun.duration,
            .25f*std::max(0,gun.cooldown-gun.spacing+4),gun.loading!=0 || kit.seated()!=Inventory::none,parts};
}
} // namespace top::range
