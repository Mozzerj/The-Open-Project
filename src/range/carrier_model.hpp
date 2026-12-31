// vehicle_view.hpp uses this file to attach named rigid meshes to the hull, seats and moving panels.
// Session assets map named parts to physics anchors. The presentation owns the decoded model.
#pragma once
#include "session_assets.hpp"
#include "rigid_asset.hpp"

namespace top::range {
template<class Emit>
inline void appendVehicleParts(const RigidAsset& asset,Emit emit,const Truck& v,bool distant,const Mesh& tyre,const SessionAssets& resources=top::range::assets()) {
    auto draw=[&](const std::string& name,infantry::Frame frame) {
        auto part=asset.parts.find(name);
        if(part==asset.parts.end()) return false;
        emit(part->second,frame);
        return true;
    };
    auto f=v.body.pose;
    if(!(distant && draw("distant",f)) && !draw("body",f))
        throw std::runtime_error("Vehicle model requires a body mesh");
    if(!asset.suspension.empty()) {
        for(int i=0;i<v.spec().count;++i) {
            auto& leg=asset.suspension[i];
            auto pose=v.wheelFrame(i);
            if(!leg.strut.empty()) {
                auto strut=f.at(leg.mount);
                // Compress along the body's vertical axis. The upper pivot
                // stays fixed while the lower end follows the measured hub.
                // A detached wheel must not pull the strut along with it.
                if(!v.missing(3+i)) strut.y=strut.y+(pose.o-f.point(leg.hub))*leg.inverseDrop;
                emit(leg.strut,strut);
            }
            emit(leg.wheel,pose);
        }
        return;
    }
    draw("turret",f.at(resources.turret).turn(v.turretYaw));
    for(int i=0;i<v.spec().count;++i) {
        auto pose=v.wheelFrame(i);
        if(v.missing(3+i) && draw("wheel.broken",pose)) continue;
        if(distant && draw("rolling",pose)) continue;
        if(size_t(i)<resources.wheels.size() && !resources.wheels[i].empty() && draw(resources.wheels[i],pose)) continue;
        if(!draw("wheel",pose)) emit(tyre,pose.tilt(infantry::pi*.5f));
    }
    if(v.spec().walkable) for(int i=0;i<int(v.panels.size());++i) {
        auto& name=resources.panels[i%panelsPerSide];
        auto frame=v.visiblePanel(i);
        if(v.missing(v.panelSlot(i)) && draw(name+".broken",frame)) continue;
        draw(name,frame);
    }
    if(distant) return;
    draw("cabin",f);
    for(int i=0;i<v.spec().capacity;++i) {
        if(!v.seatEnabled(i)) continue;
        auto mount=f.at(v.spec().seats[i]).turn(v.spec().facing(i));
        if(v.spec().role(i)==Station::gunner) mount=mount.turn(v.turretYaw);
        draw(size_t(i)>=resources.seats.size() || resources.seats[i].empty()?"seat":resources.seats[i].c_str(),mount);
    }
}
}
