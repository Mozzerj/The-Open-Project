#pragma once
#include "frame.hpp"
#include "rifle.hpp"

namespace top::range {
inline WeaponView weaponView(const Rifle& gun) {
    return {gun.ammo,gun.reserve,gun.shots,float(gun.loading)/Rifle::reloadTime,
            .25f*std::max(0,gun.cooldown-Rifle::interval+4)};
}
} // namespace top::range
