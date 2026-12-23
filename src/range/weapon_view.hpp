#pragma once
#include "frame.hpp"
#include "range_cues.hpp"
#include "rifle.hpp"

namespace top::range {
inline WeaponSounds weaponSounds(const Rifle& weapon,Fittings parts={}) {
    return {weapon.shots,weapon.emptyClicks,weapon.removals,weapon.insertions,parts.muzzle()};
}

inline WeaponView weaponView(const Rifle& gun,const Inventory& kit) {
    return {gun.ammo(kit),kit.carried(),gun.shots,float(gun.loading)/Rifle::reloadTime,
            .25f*std::max(0,gun.cooldown-Rifle::interval+4),gun.loading!=0 || kit.seated()!=Inventory::none,kit.fittings()};
}
} // namespace top::range
