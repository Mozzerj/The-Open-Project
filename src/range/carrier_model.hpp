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
        auto* wing=v.spec().wing.get();
        const float retraction=wing?v.flight.retraction:0;
        const float close=infantry::ease((retraction-gearClearance)/(1-gearClearance));
        for(int i=0;i<v.spec().count;++i) {
            auto& leg=asset.suspension[i];
            bool missing=v.missing(3+i);
            auto strut=f.at(leg.mount);
            if(wing) {
                auto& cfg=wing->legs[i];
                auto& door=asset.hinges[i];
                if(!door.mesh.empty()) emit(door.mesh,f.at(door.pivot).tilt(close*cfg.door));
                if(!missing && retraction>=1) continue;
                if(!missing && retraction>0) strut=gearPivot(strut,cfg,retraction);
            }
            auto pose=v.wheelFrame(i);
            if(!leg.strut.empty()) {
                // The top stays fixed. A detached wheel never pulls the leg.
                if(!missing) strut.y=strut.y+(pose.o-strut.point(leg.hub-leg.mount))*leg.inverseDrop;
                emit(leg.strut,strut);
            }
            emit(leg.wheel,pose);
        }
        if(wing) for(size_t i=0;i<wing->surfaces.size();++i) {
            auto& part=asset.hinges[wing->legs.size()+i];
            if(part.mesh.empty()) continue;
            auto& surface=wing->surfaces[i];
            if(surface.section>=0 && v.missing(surface.section)) {
                // The mesh is relative to its hinge. Once loose, only the
                // physical fragment drives it, including any parent offset.
                const auto& zone=v.spec().damage.zones[surface.section];
                emit(part.mesh,v.sectionFrame(surface.section).at(part.pivot-zone.centre));
                continue;
            }
            float angle=surface.pitch*v.flight.elevator+surface.roll*v.flight.aileron+surface.yaw*v.flight.rudder;
            auto hinge=f.at(part.pivot);
            emit(part.mesh,surface.vertical?hinge.turn(angle):hinge.pitch(-angle));
        }
        return;
    }
    draw("turret",f.at(resources.turret).turn(v.turretYaw));
    for(int i=0;i<v.spec().count;++i) {
        if(v.flight.retraction>=1 && !v.missing(3+i)) continue;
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
