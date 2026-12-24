// vehicle_view.hpp uses this file to attach named rigid meshes to the hull, seats and moving panels.
// It uses session_assets.hpp to hold the selected visual resources and starting object data.
#pragma once
#include "session_assets.hpp"
#include "rigid_asset.hpp"

namespace top::range {
inline const RigidAsset& carrierAsset() {
    static const RigidAsset asset(resources.vehicle);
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
    for(int i=0;i<int(v.panels.size());++i) draw(resources.panels[i%panelsPerSide].c_str(),v.panel(i));
    if(distant) return;
    draw("cabin",f);
    for(int i=0;i<v.spec().capacity;++i) {
        auto mount=f.at(v.spec().seats[i]).turn(v.spec().facing(i));
        if(v.spec().role(i)==Station::gunner) mount=mount.turn(v.turretYaw);
        draw(resources.seats[i].empty()?"seat":resources.seats[i].c_str(),mount);
    }
}
}
