#pragma once
#include "rigid_asset.hpp"

namespace top::range {
inline const RigidAsset& carrierAsset() {
    static const RigidAsset asset("assets/vehicles/btr80.mesh");
    return asset;
}
template<class Emit>
inline void appendCarrier(Emit emit,const Truck& v,bool distant) {
    const auto& asset=carrierAsset();
    auto draw=[&](const char* name,infantry::Frame frame) {
        emit(asset.parts.at(name),frame);
    };
    auto f=v.body.pose;
    draw(distant ? "distant" : "body",f);
    draw("turret",f.at({0,1.18f,.78f}).turn(v.turretYaw));
    for(int i=0;i<v.spec().count;++i) draw(distant ? "rolling" : "wheel",v.wheels[i].pose);
    constexpr const char* names[]{"upper","step","hatch","visor"};
    for(int i=0;i<int(v.panels.size());++i) draw(names[i%panelsPerSide],v.panel(i));
    if(distant) return;
    draw("cabin",f);
    for(int i=0;i<v.spec().capacity;++i) {
        auto mount=f.at(v.spec().seats[i]).turn(v.spec().facing(i));
        if(v.spec().role(i)==Station::gunner) mount=mount.turn(v.turretYaw);
        draw("seat",mount);
    }
}
}
