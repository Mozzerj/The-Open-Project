#pragma once
#include "frame.hpp"
#include "range_cues.hpp"
#include "rifle.hpp"

namespace top::range {
inline WeaponSounds weaponSounds(const Rifle& weapon) {
    return {weapon.shots,weapon.emptyClicks,weapon.removals,weapon.insertions};
}

inline WeaponView weaponView(const Rifle& gun) {
    return {gun.ammo(),gun.reserve(),gun.shots,float(gun.loading)/Rifle::reloadTime,
            .25f*std::max(0,gun.cooldown-Rifle::interval+4),gun.loading!=0 || gun.magazines.seated!=Magazines::none};
}
} // namespace top::range
