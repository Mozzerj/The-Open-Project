// shell.hpp and content.cpp use this file to compile public package records into the selected session's typed settings.
// It uses the catalogue for stable references and Assembly for checked power links.
#pragma once
#include "controls.hpp"
#include "../game/ai/policy.hpp"
#include "../content/assembly.hpp"
#include "../content/pose.hpp"
#include "../engine/persistence/profile.hpp"
#include "../engine/public/providers.hpp"
#include "scene.hpp"
#include "../game/ai/navigation_tiles.hpp"
#include "../game/characters/control.hpp"
#include "../engine/network/visibility.hpp"
#include "rifle.hpp"
#include "vehicle.hpp"
#include "care.hpp"
#include "wardrobe.hpp"
#include <sstream>
#include <charconv>

namespace top::range::data {
using namespace top::content;
inline fs::path resourcePath(const Catalog& c,const Record& r,const std::string& key,bool directory=false) {
    auto& asset=c.link(r,key,"resource");
    fs::path path=asset.require("path");
    check(!path.has_root_path() && path.string().find(':')==std::string::npos,asset.id+" invalid path");
    check(std::none_of(path.begin(),path.end(),[](const auto& part){return part=="..";}),asset.id+" invalid path");
    auto root=fs::canonical(fs::absolute(asset.directory.empty()?fs::path("."):asset.directory));
    auto target=fs::canonical(root/path);
    auto relative=target.lexically_relative(root);
    check(!relative.empty() && *relative.begin()!=".." &&
          (directory ? fs::is_directory(target) : fs::is_regular_file(target)),asset.id+" invalid resource");
    return target;
}
inline std::string resource(const Catalog& c,const Record& r,const std::string& key,bool directory=false) {
    return resourcePath(c,r,key,directory).string()+(directory?"/":"");
}
#include "../engine/public/simulation_content.inc"
// Resolve paths at the defining package, including inherited model fields.
inline std::string modelPath(const Catalog& c,const Record& r,std::shared_ptr<const model::Asset>* visual=nullptr) {
    auto id=r.require("model");
    if(!c.records.contains(id) || c.records.at(id).get("kind")!="model") {
        auto path=resource(c,r,"model");
        if(visual && path.ends_with(".top2")) *visual=std::make_shared<model::Asset>(model::load(path));
        return path;
    }
    c.link(r,"model","model");
    auto& result=c.modelFor(id);
    auto& a=*result.asset;
    check(std::any_of(a.levels[0].begin(),a.levels[0].end(),[&](auto& p){return a.nodes[p.node].name=="body";}),
          r.id+" needs a named body mesh in "+id);
    if(visual) *visual=result.asset;
    return result.path.string();
}
inline Vec vector3(const std::array<float,3>& a) {return {a[0],a[1],a[2]};}
// Keep legacy channel numbers at the import boundary. Repeated hit boxes
// can address one named component without contributing mass a second time.
// Resolve service policies at load time. No vehicle names or mesh lookups
// enter the fixed step. A mission may restrict the same inherited definitions.
inline void serviceProfile(const Record& r,VehicleSpec& s,const Record* mission=nullptr) {
    auto& a=s.service;
    auto number=[&](std::string key,float def,double lo=0,double hi=1e6) {
        return r.values.contains(key)?float(r.number(key,lo,hi)):def;
    };
    a.parts.clear();
    a.points.clear();
    for(auto& z:s.damage.zones) {
        auto k="repair."+z.id+".";
        RepairRule b;
        b.basic=number(k+"basic",b.basic,0,1);
        b.field=number(k+"field",std::max(b.basic,b.field),0,1);
        check(b.field>=b.basic,r.id+" field limit below basic limit");
        b.seconds=number(k+"seconds",b.seconds,.01f);
        b.replace=z.kind=="wheel";
        if(r.values.contains(k+"replace")) {
            auto value=r.get(k+"replace");
            check(value=="true" || value=="false",r.id+" invalid replace flag");
            b.replace=value=="true";
        }
        a.parts.push_back(b);
    }
    for(auto& [key,val]:r.values) {
        if(key.starts_with("repair.")) {
            auto cut=key.rfind('.');
            check(cut>7 && s.damage.index(key.substr(7,cut-7))>=0,r.id+" unknown repair part "+key);
        }
        if(!key.starts_with("recovery.")) continue;
        auto cut=key.rfind('.');
        check(cut>9 && r.values.contains(key.substr(0,cut)+".limit_kn"),r.id+" missing recovery rating "+key);
        if(!key.ends_with(".limit_kn")) continue;
        auto k=key.substr(0,key.size()-8);
        RecoveryPoint p;
        p.id=k.substr(9,k.size()-10);
        p.at={number(k+"x",0,-100,100),number(k+"y",0,-100,100),number(k+"z",0,-100,100)};
        p.part=s.damage.index(r.get(k+"part","hull"));
        check(!p.id.empty() && p.part>=0,r.id+" invalid recovery point "+key);
        p.limit=number(key,0,.01f,100000)*1000;
        p.pull=number(k+"pull_kn",0,0,100000)*1000;
        p.length=number(k+"length_m",15,.5f,200);
        p.speed=number(k+"speed_mps",.65f,.01f,5);
        a.points.push_back(p);
    }
    if(r.values.contains("service.fold_seat")) {
        check(s.capacity>1,r.id+" cannot remove driver");
        a.foldSeat=r.integer("service.fold_seat",1,s.capacity-1);
        check(s.role(a.foldSeat)==Station::passenger && s.alternateDriver!=a.foldSeat,r.id+" requires a passenger seat");
    }
    a.reach=number("service.reach_m",2.6f,.1,10);
    a.level=r.values.contains("service.level")?r.integer("service.level",0,3):0;
    a.kits=r.values.contains("service.materials")?r.integer("service.materials",0,100000):0;
    a.fuel=number("service.fuel_l",0);
    a.supply=number("service.ammo",0);
    a.charge=number("service.charge_ah",0);
    a.foam=number("service.foam",0);
    a.radius=number("service.radius_m",8,.1f,100);
    a.deckKg=number("service.deck_kg",0);
    if(a.deckKg) {
        a.deckHeight=number("service.deck_y",1,-10,20);
        a.deckLength=number("service.deck_length",0,.1f,100);
        a.deckWidth=number("service.deck_width",0,.1f,30);
        check(a.deckWidth && a.deckLength,r.id+" missing transport deck dimensions");
    }
    if(!mission) return;
    auto value=[&](std::string name,float def,double lo=0,double hi=1e6) {
        auto key="service."+name;
        return mission->values.contains(key)?float(mission->number(key,lo,hi)):def;
    };
    auto flag=[&](std::string name,bool fallback=false) {
        auto v=mission->get("service."+name,fallback?"true":"false");
        check(v=="true" || v=="false",mission->id+" invalid service flag "+name);
        return v=="true";
    };
    a.enabled=flag("enabled",true);
    a.qualified=flag("require_mechanic");
    a.materials=flag("require_materials");
    a.mobileRebuild=flag("field_rebuild");
    a.proximity=flag("proximity");
    a.scale=value("time_scale",1,.001,100);
    a.fieldSeconds=value("field_seconds",120,.01f);
    a.shopSeconds=value("workshop_seconds",240,.01f);
    a.siteRadius=value("workshop_radius",0,0,1000);
    a.site={value("workshop_x",0,-1e6f),value("workshop_y",0,-1e6f),value("workshop_z",0,-1e6f)};
}
inline Skin impactRole(std::string_view value) {
    for(unsigned i=0;i<std::size(skinNames);++i) if(value==skinNames[i]) return Skin(i);
    check(false,"Unknown impact role "+std::string(value));
    return {};
}
inline void compileDamage(const Record& r,const Assembly& graph,VehicleSpec& s,bool bench=false) {
    auto& d=s.damage;
    auto mode=r.get("damage_mode","components");
    check(mode=="components" || mode=="threshold" || mode=="disabled",r.id+" invalid damage_mode");
    d.mode=mode=="components" ? DamageMode::components :
        mode=="threshold" ? DamageMode::threshold : DamageMode::disabled;
    auto number=[&](const std::string& key,float fallback,float max=1e6f) {
        return r.values.contains(key) ? float(r.number(key,0,max)) : fallback;
    };
    d.overheat=number("overheat_c",std::max(s.operatingC+30,135.f));
    d.thermalLoss=number("thermal_loss",.02f);
    check(d.overheat>s.operatingC,r.id+" overheat_c must exceed normal operating temperature");
    d.crash=number("crash_damage",d.crash);
    d.fireRate=number("fire_damage",d.fireRate);
    d.burnRate=number("burn_lps",d.burnRate);
    d.suppression=number("suppression",0);
    d.dent=number("dent_m",d.dent,.5f);
    auto& zones=d.zones;
    zones.resize(3+s.count+(s.walkable?8:0));
    auto impact=[&](DamageZone& zone,const std::string& key) {
        auto type=r.get(key,"inherit");
        if(type!="metal" && type!="ordinary" && type!="inherit") zone.skin=impactRole(type);
        return type=="metal"?DamageZone::Impact::metal:
               type=="ordinary"?DamageZone::Impact::ordinary:DamageZone::Impact::inherit;
    };
    zones[0].impact=impact(zones[0],"hull_impact");
    zones[0].id="hull"; zones[0].kind="hull";
    zones[0].exposure=number("hull_exposure",0,1);
    zones[0].armour=number("hull_armour",0);
    std::vector<int> slots(graph.parts.size(),-1);
    float detachable=0;
    for(size_t n=0;n<graph.parts.size();++n) {
        const auto& p=graph.parts[n];
        auto k="part."+p.id+".";
        bool wheel=!bench && p.type=="wheel",door=!bench && p.type=="door";
        if(!bench && (p.type=="box" || p.type=="seat")) {
            check(!r.values.contains(k+"impact"),r.id+" set impact on the target section "+p.id);
            check(!r.values.contains(k+"strength"),r.id+" attach breakable geometry to a section");
            continue;
        }
        int slot;
        if(wheel) slot=3+r.integer(k+"slot",0,s.count-1);
        else if(door) slot=3+s.count+r.integer(k+"slot",0,3);
        else if(p.type=="engine" && zones[1].id.empty()) slot=1;
        else if(p.type=="tank" && zones[2].id.empty()) slot=2;
        else {slot=int(zones.size());zones.emplace_back();}
        slots[n]=slot;
        auto& z=zones[slot];
        check(p.id!="hull",r.id+" reserved damage name hull");
        z.id=p.id; z.kind=p.type; z.mesh=p.mesh;
        z.impact=impact(z,k+"impact");
        z.centre=vector3(p.centre);z.half=vector3(p.half);
        z.exposure=number(k+"exposure",0,1);
        z.armour=number(k+"armour",0);
        z.resistance=number(k+"resistance",1);
        check(z.resistance>0,r.id+" invalid resistance "+p.id);
        z.mass=number(k+"mass_kg",wheel?s.wheelKg:door?number("panel_kg",12):0);
        z.strength=number(k+"strength",wheel?number("wheel_strength",0):door?number("panel_strength",0):0);
        z.ignition=number(k+"ignition",0);
        z.spread=number(k+"spread",0);
        z.capacity=number(k+"resource",0);
        z.loss=number(k+"loss",0);
        z.heat=number(k+"heat",0);
        if(wheel) z.half={s.width*.5f,s.wheelRadius(slot-3),s.wheelRadius(slot-3)};
        if(z.strength) check(z.mass>0 && z.half.x>0,r.id+" breakable part needs mass and volume "+p.id);
        if(z.mass) detachable+=z.mass*(door?2:1);
        if(door) {
            zones[slot+4]=z;
            zones[slot+4].id+=".right";
            zones[slot+4].centre.x*=-1;
        }
        if(p.type=="battery") d.battery=slot;
        if(p.type=="axle") d.drive=slot;
        if(p.type=="cooling") d.cooling=slot;
        if(p.type=="steering") d.steering=slot;
        if(p.type=="brakes") d.brakes=slot;
        if(p.type=="rack") {
            check(d.rack<0,r.id+" duplicate cargo rack");
            d.rack=slot;
        }
    }
    if(!bench) check(!zones[1].id.empty() && !zones[2].id.empty(),r.id+" incomplete propulsion");
    check(detachable<s.dryKg,r.id+" assigned component mass exceeds dry mass");
    for(size_t n=0;n<slots.size();++n) {
        auto& p=graph.parts[n];
        if(!bench && p.type=="box") {
            auto k="part."+p.id+".";
            auto& m=s.shell[r.integer(k+"slot",0,s.modules-1)];
            if(r.values.contains(k+"target")) {
                m.part=d.index(r.require(k+"target"));
                check(m.part>=0,r.id+" unknown damage target "+p.id);
            }
            if(m.part>0 && !zones[m.part].half.x) zones[m.part].centre=m.center;
        }
        if(slots[n]<0) continue;
        auto& z=zones[slots[n]];
        if(p.input>=0) z.input=slots[p.input];
        if(p.parent>=0) {
            z.parent=slots[p.parent];
            check(z.parent>=0,r.id+" unsupported structural parent "+p.id);
            if(!bench && p.type=="door") zones[slots[n]+4].parent=z.parent;
        }
    }
    // The chassis must retain collision even after every authored split.
    if(!bench) {
        bool fixed=false;
        for(int n=0;n<s.modules;++n) {
            int part=s.shell[n].part;
            while(part>=0 && !zones[part].strength) part=zones[part].parent;
            if(part<0) {fixed=true;break;}
        }
        check(fixed,r.id+" needs at least one permanent hull box");
    }
}
inline VehicleSpec vehicle(const Record& r,bool walkable,SessionAssets* assets=nullptr,const Record* mission=nullptr) {
    check(r.require("entry")== (walkable?"walk":"direct"),r.id+" invalid entry mode");
    // Always start clean. A previously installed mission cannot supply
    // optional component settings to the next vehicle.
    VehicleSpec s{};
    s.walkable=walkable;
    auto toggle=[&](const std::string& key,bool fallback) {
        auto v=r.get(key,fallback?"true":"false");
        check(v=="true" || v=="false",r.id+" invalid "+key);
        return v=="true";
    };
    const bool flying=r.get("motion","ground")=="rotorcraft";
    const bool thrust=r.get("motion")=="thrust";
    check(flying || thrust || r.get("motion","ground")=="ground",r.id+" unknown motion provider");
    auto rig=r.get("model_rig");
    check(rig.empty() || (rig=="wheeled" && !flying && !r.get("model").empty()),r.id+" invalid model rig");
    if(assets) assets->wheeledRig=rig=="wheeled";
    s.locking=toggle("locking",true);
    s.inflation=toggle("inflation",true);
    s.speedAssist=toggle("speed_assist",true);
    if(r.values.contains("lamp_x")) s.lamp={float(r.number("lamp_x",-10,10)),float(r.number("lamp_y",-10,10)),float(r.number("lamp_z",-20,20))};
    if(r.values.contains("lamp_power")) s.lampPower=float(r.number("lamp_power",0,5000));
    if(r.values.contains("lamp_dip_deg")) s.lampDip=std::tan(float(r.number("lamp_dip_deg",-20,45))*infantry::pi/180);
    if(r.values.contains("lamp_inner_deg")) s.lampInner=std::cos(float(r.number("lamp_inner_deg",0,85))*infantry::pi/180);
    if(r.values.contains("lamp_outer_deg")) s.lampOuter=std::cos(float(r.number("lamp_outer_deg",1,89))*infantry::pi/180);
    check(s.lampInner>s.lampOuter,r.id+" lamp_inner_deg must be smaller than lamp_outer_deg");
    s.authored=true;
    // A wing can overhang the wheel track. Keep the full footprint plus
    // one step of flight inside the streamed collision neighbourhood.
    const bool fixedWing=toggle("flight.fixed_wing",false);
    s.halfWidth=float(r.number("half_width_m",.3,fixedWing?24:10));
    s.halfLength=float(r.number("half_length_m",.5,20));
    auto anchor=[&](std::string name,std::optional<Vec>& out) {
        if(r.values.contains(name+"_x") || r.values.contains(name+"_y") || r.values.contains(name+"_z"))
            out=Vec{float(r.number(name+"_x",-s.halfWidth,s.halfWidth)),float(r.number(name+"_y",-4,4)),
                    float(r.number(name+"_z",-s.halfLength-5,s.halfLength+5))};
    };
    anchor("hitch",s.hitch);
    anchor("drawbar",s.drawbar);
    if(r.values.contains("swing_rad")) s.swing=float(r.number("swing_rad",.05,1.55));
    if(!flying){
        s.bellyHeight=float(r.number("belly_y",-4,4));
        s.bellyLength=float(r.number("belly_length_m",.1,s.halfLength));
        s.suspensionMin=float(r.number("suspension_min_m",0,2));
        s.suspensionMax=float(r.number("suspension_max_m",s.suspensionMin+.001,3));
        s.sag=float(r.number("sag_m",.01,s.suspensionMax-s.suspensionMin));
        s.damping=float(r.number("damping",.1,10));
        s.maxSteer=float(r.number("steer_rad",0,1.5));
    }
    s.hullDamage=float(r.number("hull_damage",0,1));
    s.moduleDamage=float(r.number("module_damage",0,1));
    s.leak=float(r.number("leak_lps",0,100));
    if(walkable) {
        s.aisleHalf=float(r.number("aisle_half_m",.1,s.halfWidth));
        s.aisleRear=float(r.number("aisle_rear_m",-s.halfLength,s.halfLength));
        s.aisleFront=float(r.number("aisle_front_m",s.aisleRear+.01,s.halfLength));
    }
    s.dryKg=float(r.number("mass_kg",100,100000));
    auto graph=Assembly::compile(r);
    s.shell.resize(std::count_if(graph.parts.begin(),graph.parts.end(),[](auto& p){return p.type=="box";}));
    s.count=0; s.capacity=0;
    for(auto& p:graph.parts) {
        s.count+=p.type=="wheel";
        s.capacity+=p.type=="seat";
    }
    // Assembly already bounds total parts. Allocate only authored contacts.
    if(flying)check(s.count==0,r.id+" skid aircraft cannot have wheels");
    else check(s.count>=3,r.id+" expected at least three wheels, single wheel last");
    s.mounts.resize(s.count);
    s.steering.resize(s.count);
    s.parkingTorque.resize(s.count);
    s.driveWeights.resize((s.count+1)/2);
    if(thrust) {
        s.dryCentre={float(r.number("centre_x",-s.halfWidth,s.halfWidth)),float(r.number("centre_y",-4,4)),
                     float(r.number("centre_z",-s.halfLength,s.halfLength))};
        s.radii.resize(s.count);
        s.brakeTorque.resize(s.count);
        s.springMass.resize(s.count);
    }
    if(assets) assets->wheels.resize(s.count);
    check(s.capacity>=(walkable?2:1),r.id+" invalid seat count");
    s.seats.resize(s.capacity);
    s.roles.resize(s.capacity);
    s.angles.resize(s.capacity);
    if(assets) assets->seats.resize(s.capacity);
    if(r.values.contains("alternate_driver")) s.alternateDriver=r.integer("alternate_driver",1,s.capacity-1);
    int axles=0;
    std::set<int> seats,boxes,doors,wheels;
    for(auto& p:graph.parts) {
        std::string key="part."+p.id+".";
        if(thrust && p.type=="engine") {
            check(!s.thrustN,r.id+" expected one thrust engine");
            s.thrustN=float(r.number(key+"thrust_n",1,1000000));
            s.idleRpm=p.idle; s.maxRpm=p.maximum;
            s.ambientC=p.cold; s.operatingC=p.hot; s.thermalSeconds=p.seconds;
            s.idleLph=p.idleBurn; s.loadedLph=p.burn;
            s.fuelLitres=graph.parts.at(p.input).litres;
            if(p.starter>=0) {
                auto& battery=graph.parts.at(p.starter);
                s.capacityAh=battery.capacityAh; s.initialAh=battery.initialAh;
                s.startAh=battery.startAh; s.chargeA=battery.chargeA;
            }
        } else if(p.type=="landing_gear") {
            ++axles;
            s.width=float(r.number(key+"width_m",.05,1.5));
            s.wheelKg=float(r.number(key+"wheel_kg",1,1000));
            s.pressure=s.reduced=float(r.number(key+"pressure_kpa",10,2000));
            s.parking=float(r.number(key+"parking_nm",0,100000));
        } else if(p.type=="axle") {
            check(!thrust,r.id+" thrust propulsion needs free-rolling landing gear");
            ++axles;
            auto value=[&](const char* field,double lo,double hi){return float(r.number(key+field,lo,hi));};
            s.radius=value("radius_m",.1,1.5);
            s.width=value("width_m",.05,1.5);
            if(r.values.contains(key+"track_pitch_m")) s.trackPitch=value("track_pitch_m",0,3);
            s.wheelKg=value("wheel_kg",1,1000);
            s.pressure=value("pressure_kpa",10,2000);
            s.reduced=value("reduced_kpa",10,s.pressure);
            s.brake=value("brake_nm",0,100000);
            s.parking=value("parking_nm",0,100000);
            s.secondSteer=value("second_steer_rad",0,1.5);
            s.reduction=value("low_ratio",1,20);
            auto& drive=graph.parts.at(p.input);
            auto& engine=graph.parts.at(drive.input);
            if(engine.starter>=0) {
                auto& battery=graph.parts.at(engine.starter);
                s.capacityAh=battery.capacityAh; s.initialAh=battery.initialAh;
                s.startAh=battery.startAh; s.chargeA=battery.chargeA;
            }
            s.fuelLitres=graph.parts.at(engine.input).litres;
            s.finalDrive=drive.ratio;
            auto gear="part."+drive.id+".";
            if(r.values.contains(gear+"forward")) {
                s.gears.clear();
                std::istringstream ratios(r.require(gear+"forward"));
                for(std::string ratio;ratios>>ratio;) {
                    float value=float(numeric(ratio,gear,.01,100));
                    check(s.gears.size()<32 && (s.gears.empty() || value<s.gears.back()),r.id+" expected descending gear ratios");
                    s.gears.push_back(value);
                }
                check(!s.gears.empty(),r.id+" no forward gears");
            }
            if(r.values.contains(gear+"reverse")) s.reverse=float(r.number(gear+"reverse",.01,100));
            if(r.values.contains(gear+"downshift")) s.downshift=float(r.number(gear+"downshift",0,.99));
            if(r.values.contains(gear+"upshift")) s.upshift=float(r.number(gear+"upshift",0,1));
            check(s.downshift<s.upshift,r.id+" overlapping shift thresholds");
            s.idleRpm=engine.idle; s.maxRpm=engine.maximum;
            s.torque=engine.torque;
            s.ambientC=engine.cold; s.operatingC=engine.hot; s.thermalSeconds=engine.seconds;
            s.idleLph=engine.idleBurn; s.loadedLph=engine.burn;
        } else if(p.type=="wheel") {
            int i=r.integer(key+"slot",0,s.count-1);
            check(wheels.insert(i).second,r.id+" duplicate wheel slot");
            s.mounts[i]=vector3(p.centre);
            if(!rig.empty()) check(!p.mesh.empty(),r.id+" missing wheel mesh "+p.id);
            if(thrust) {
                s.radii[i]=float(r.number(key+"radius_m",.1,1.5));
                s.brakeTorque[i]=float(r.number(key+"brake_nm",0,100000));
                s.springMass[i]=float(r.number(key+"spring_mass_kg",1,100000));
            } else check(!r.values.contains(key+"radius_m") && !r.values.contains(key+"brake_nm") &&
                         !r.values.contains(key+"spring_mass_kg"),r.id+" per-leg tuning requires landing gear");
            if(assets) assets->wheels[i]=p.mesh;
        } else if(p.type=="seat") {
            int i=r.integer(key+"slot",0,s.capacity-1);
            static const char* names[]{"driver","commander","gunner","passenger"};
            auto role=std::find(std::begin(names),std::end(names),p.role);
            check(seats.insert(i).second && role!=std::end(names) && (i==0)==(p.role=="driver") &&
                  (walkable || i==0 || p.role=="passenger"),r.id+" invalid station "+p.id);
            s.roles[i]=Station(role-std::begin(names));
            s.angles[i]=float(r.number(key+"facing_rad",-6.29,6.29));
            s.seats[i]=vector3(p.centre);
            if(assets) assets->seats[i]=p.mesh;
        } else if(p.type=="box") {
            int i=r.integer(key+"slot",0,int(s.shell.size())-1);
            check(boxes.insert(i).second,r.id+" duplicate box slot");
            check(*std::min_element(p.half.begin(),p.half.end())>=.02f,r.id+" box half extent below 0.02 m");
            s.shell[i]={vector3(p.centre),vector3(p.half),
                        r.values.contains(key+"target")?0:r.integer(key+"damage",0,2)};
        } else if(p.type=="door") {
            int i=r.integer(key+"slot",0,3);
            check(walkable && doors.insert(i).second,r.id+" invalid hinge");
            if(assets && !p.mesh.empty()) assets->panels[i]=p.mesh;
            s.hinges[i]={vector3(p.centre),float(r.number(key+"angle_rad",.01,3.14)),vector3(p.half)};
        } else check(flying || p.type!="rotor",r.id+" rotors require an aircraft assembly");
    }
    // Resolve wheel overrides after the axle, independent of component names.
    float total=0;
    for(auto& p:graph.parts) if(p.type=="wheel") {
        auto key="part."+p.id+".";
        int i=r.integer(key+"slot",0,s.count-1);
        s.steering[i]=r.values.contains(key+"steer_rad") ? float(r.number(key+"steer_rad",0,1.5)) :
                      (i<2?s.maxSteer:i<4?s.secondSteer:0);
        s.parkingTorque[i]=toggle(key+"parking",i>=s.count/2)?s.parking:0;
        if(thrust) {
            check(!r.values.contains(key+"drive_weight"),r.id+" landing gear cannot drive");
            continue;
        }
        if(i%2) check(!r.values.contains(key+"drive_weight"),r.id+" set drive weight on the first wheel of each pair");
        else {
            auto weight=r.values.contains(key+"drive_weight") ? float(r.number(key+"drive_weight",0,100)) : 1.f;
            s.driveWeights[i/2]=weight;
            total+=weight;
        }
    }
    if(s.trackPitch>0) {
        check(s.count%2==0 && s.trackPitch>=.05f,r.id+" tracks need paired contacts and at least 5 cm pitch");
        for(int i=0;i<s.count;i+=2) {
            auto a=s.mounts[i],b=s.mounts[i+1];
            check(a.x>0 && b.x<0 && std::abs(a.z-b.z)<.01f,r.id+" track slots need +X then -X at matching Z");
            for(int k=0;k<i;k+=2)
                check(std::abs(s.mounts[k].z-a.z)>.01f,r.id+" duplicated track support");
        }
    }
    if(thrust) {
        check(s.thrustN>0,r.id+" requires a thrust engine");
        s.radius=*std::max_element(s.radii.begin(),s.radii.end());
        s.brake=*std::max_element(s.brakeTorque.begin(),s.brakeTorque.end());
        check(s.brake>0,r.id+" needs at least one braked wheel");
    } else {
        check(flying || total>0,r.id+" requires a driven axle");
        for(auto& weight:s.driveWeights) weight/=total;
    }
    s.modules=int(boxes.size());
    check(axles==(flying?0:1) && int(wheels.size())==s.count && int(seats.size())==s.capacity && s.modules && *boxes.rbegin()==s.modules-1 &&
          (!walkable || doors.size()==4),r.id+" incomplete running gear, seat, panel or hull slots");
    compileDamage(r,graph,s);
    if(thrust) s.damage.drive=1;
    if(fixedWing) {
        check(std::hypot(s.halfWidth,s.halfLength)<=30,r.id+" fixed-wing half diagonal exceeds 30 m");
        check(thrust,r.id+" fixed wings need thrust and rolling gear");
        auto wing=std::make_shared<FixedWing>();
        wing->taxiThrust=float(r.number("flight.taxi_thrust_n",1,s.thrustN));
        wing->dragArea=float(r.number("flight.drag_m2",0,500));
        wing->gearArea=float(r.number("flight.gear_drag_m2",0,100));
        wing->rate=float(r.number("flight.actuator_rate",.01,100));
        wing->gearSeconds=float(r.number("flight.gear_seconds",.1,120));
        wing->legs.resize(s.count);
        bool pitch=false,roll=false,yaw=false;
        for(auto& p:graph.parts) {
            auto k="part."+p.id+".";
            if(p.type=="wheel") {
                auto& leg=wing->legs[r.integer(k+"slot",0,s.count-1)];
                leg.pivot={float(r.number(k+"hinge_x",-s.halfWidth,s.halfWidth)),
                           float(r.number(k+"hinge_y",-50,50)),float(r.number(k+"hinge_z",-s.halfLength,s.halfLength))};
                leg.pitch=float(r.number(k+"retract_pitch_rad",-3.15,3.15));
                leg.roll=float(r.number(k+"retract_roll_rad",-3.15,3.15));
                leg.doorMesh=r.get(k+"door_mesh");
                if(!leg.doorMesh.empty()) leg.door=float(r.number(k+"door_roll_rad",-3.15,3.15));
                check(leg.pitch || leg.roll,r.id+" missing retract angle for "+p.id);
            }
            if(p.type!="surface") continue;
            auto& panel=wing->surfaces.emplace_back();
            panel.mesh=p.mesh;
            panel.section=s.damage.index(p.id);
            if(r.values.contains(k+"retained_area")) {
                int root=panel.section;
                while(root>=0 && !s.damage.zones[root].strength) root=s.damage.zones[root].parent;
                check(root>=0,r.id+" retained_area needs a breakable section for "+p.id);
                panel.retainedArea=float(r.number(k+"retained_area",0,1));
            }
            panel.centre={float(r.number(k+"x",-s.halfWidth,s.halfWidth)),float(r.number(k+"y",-50,50)),
                          float(r.number(k+"z",-s.halfLength,s.halfLength))};
            panel.area=float(r.number(k+"area_m2",.001,1000));
            panel.slope=float(r.number(k+"slope",.01,15));
            panel.incidence=float(r.number(k+"incidence_rad",-.5,.5));
            panel.stall=float(r.number(k+"stall_rad",.05,1.45));
            panel.induced=float(r.number(k+"induced",0,2));
            panel.vertical=toggle(k+"vertical",false);
            auto angle=[&](const char* name){return r.values.contains(k+name) ? float(r.number(k+name,-1,1)) : 0.f;};
            panel.pitch=angle("pitch_rad"); panel.roll=angle("roll_rad"); panel.yaw=angle("yaw_rad");
            pitch|=panel.pitch!=0; roll|=panel.roll!=0; yaw|=panel.yaw!=0;
        }
        check(pitch && roll && yaw,r.id+" define pitch, roll and yaw authority on flight surfaces");
        s.wing=std::move(wing);
    }
    if(flying){
        auto a=std::make_shared<Rotorcraft>();
        auto value=[&](const char* key,float low,float high){return float(r.number(std::string("flight.")+key,low,high));};
        auto component=[&](const char* name,const char* kind){
            auto id=r.require(std::string("flight.")+name);
            int slot=s.damage.index(id);
            check(slot>=0 && s.damage.zones[slot].kind==kind,r.id+" invalid "+name+" component "+id);
            return slot;
        };
        a->main=component("main","rotor");a->tail=component("tail","rotor");
        a->stabiliser=component("stabiliser","surface");
        check(std::count_if(graph.parts.begin(),graph.parts.end(),[](auto& p){return p.type=="rotor";})==2,
              r.id+" expected one main rotor and one tail rotor");
        auto& main=s.damage.zones[a->main];auto& tail=s.damage.zones[a->tail];
        a->gear=main.input;
        check(a->main!=a->tail && tail.input==a->gear && a->gear>=0,r.id+" expected two distinct rotors on one transmission");
        a->hub=main.centre;a->fan=tail.centre;
        check(a->hub.y>0 && a->fan.z<-.5f,r.id+" invalid rotor lever arms");
        auto& gear=graph.at(s.damage.zones[a->gear].id);
        auto& first=graph.parts[gear.input];
        a->rpm=first.maximum/gear.ratio;
        check(a->rpm>=50 && a->rpm<=2000,r.id+" invalid governed rotor RPM");
        s.fuelLitres=graph.parts[first.input].litres;
        a->tank=vector3(graph.parts[first.input].centre);
        s.ambientC=first.cold;s.operatingC=first.hot;s.thermalSeconds=first.seconds;
        auto add=[&](const auto& e){
            check(e.type=="engine" && e.input==first.input,r.id+" expected engines on shared tank");
            int slot=s.damage.index(e.id);
            for(auto& m:a->engines)check(m.slot!=slot,r.id+" duplicate aircraft engine "+e.id);
            a->engines.push_back({slot,e.torque*e.maximum*(infantry::pi/30),e.idleBurn,e.burn});
        };
        add(first);
        std::istringstream extra(r.get("flight.additional_engines"));
        for(std::string name;extra>>name;){
            check(graph.indices.contains(name),r.id+" unknown engine "+name);
            add(graph.at(name));
        }
        for(auto& p:graph.parts)if(p.type=="engine")
            check(std::any_of(a->engines.begin(),a->engines.end(),[&](auto& e){return s.damage.zones[e.slot].id==p.id;}),r.id+" unconnected engine "+p.id);
        a->radius=value("radius_m",.5f,25);a->tailRadius=value("tail_radius_m",.1f,5);
        a->tailBlades=r.integer("flight.tail_blades",2,16);
        a->tailRatio=value("tail_ratio",1,30);a->blades=r.integer("flight.blades",2,12);
        a->inertia=value("inertia_kgm2",1,100000);
        a->maxLift=value("thrust_n",100,2000000);a->cyclic=value("cyclic_rad",.01f,.6f);
        a->tailForce=value("tail_n",10,200000);a->spool=value("spool_s",1,120);
        a->friction=value("skid_friction",0,2);a->density=value("fuel_kg_l",.1f,2);
        a->response=value("response_s",.02f,3);a->induced=value("induced_factor",1,3);
        a->profile=value("profile_kw",.1f,2000)*1000;a->effect=value("ground_gain",0,.5f);
        a->vortex=value("vortex_loss",0,.95f);a->autorotate=value("freewheel_gain",0,2);
        a->assist=value("stability",0,20);a->damping=value("rate_damping",0,10);
        a->drag={value("side_m2",0,100),value("vertical_m2",0,100),value("forward_m2",0,100)};
        auto permitted=[&](const std::string& key,bool fallback){
            auto name="flight."+key;
            auto flag=mission?mission->get(name,"true"):"true";
            check(flag=="true" || flag=="false",r.id+" invalid mission "+name);
            return toggle(name,fallback) && flag=="true";
        };
        a->allowHover=permitted("allow_hover",false);
        a->allowTrim=permitted("allow_trim",true);
        a->allowPedal=permitted("allow_auto_pedal",true);
        a->allowSas=permitted("allow_sas",true);
        a->trim=toggle("flight.auto_pedal",true) && a->allowPedal;
        a->sas=toggle("flight.sas",true) && a->allowSas;
        if(r.values.contains("flight.collective_rate"))a->collectiveRate=value("collective_rate",.01f,3);
        if(r.values.contains("flight.hover_speed_mps"))a->hoverSpeed=value("hover_speed_mps",.1f,30);
        if(r.values.contains("flight.hover_gain"))a->hoverGain=value("hover_gain",.01f,2);
        a->cargo={value("cargo_x",-s.halfWidth,s.halfWidth),value("cargo_y",-4,4),
                  value("cargo_z",-s.halfLength,s.halfLength)};
        if(toggle("interior.enabled",false)){
            auto c=std::make_shared<Interior>();
            auto valid=[&](bool ok,std::string key){check(ok,r.id+" invalid interior "+key);};
            auto slot=[&](std::string id){int n=s.damage.index(id);valid(n>=0,id);return n;};
            auto position=[&](std::istream& in){
                Vec p{};
                in>>p.x>>p.y>>p.z;
                valid(in && std::abs(p.x)<=s.halfWidth+.2f && std::abs(p.y)<5 && std::abs(p.z)<=s.halfLength,"anchor");
                return p;
            };
            auto done=[&](std::istream& in,std::string key){
                std::string extra;
                valid(in && !(in>>extra),key);
            };
            c->stations=r.integer("interior.stations",1,std::min(30,s.capacity));
            valid(first.starter>=0,"starter battery");
            auto& battery=graph.parts.at(first.starter);
            s.capacityAh=battery.capacityAh;s.initialAh=battery.initialAh;s.startAh=battery.startAh;s.chargeA=battery.chargeA;
            c->generator=slot(r.require("interior.generator"));
            c->cutIn=r.number("interior.cut_in",0,1);
            c->load=r.number("interior.draw_a",0,s.chargeA);
            c->fuelLimit=r.number("interior.low_l",0,s.fuelLitres);
            c->rotorLimit=r.number("interior.low_rpm",0,a->rpm);
            c->clearance=r.number("interior.skid_m",0,10);
            c->mapRange=r.number("interior.range_m",50,100000);
            c->navigation=permitted("allow_map",true);
            auto hud=mission?mission->get("flight.hud","false"):"false";
            valid(hud=="true" || hud=="false","flight.hud");
            c->hud=hud=="true";
            if(mission && c->navigation){
                std::istringstream points(mission->get("flight.points"));
                while(points>>std::ws && !points.eof()){
                    Vec p{};
                    valid((points>>p.x>>p.z) && c->points.size()<64,"flight.points");
                    c->points.push_back(p);
                }
            }
            std::istringstream controls(r.require("interior.controls"));
            c->stick=position(controls);c->lever=position(controls);c->pedals=position(controls);
            done(controls,"controls");
            std::istringstream lamp(r.require("interior.lamp"));
            c->lamp=position(lamp);lamp>>c->intensity;
            done(lamp,"lamp");
            valid(c->intensity>=0 && c->intensity<=100,"lamp intensity");
            for(int i=0;i<r.integer("interior.doors",1,8);++i){
                std::istringstream in(r.require("interior.door."+std::to_string(i)));
                Interior::Door d{};
                d.centre=position(in);d.half=position(in);d.slide=position(in);
                in>>d.rate;
                valid(d.half.x>0 && d.half.y>0 && d.half.z>0 && std::abs(d.slide.z)>=2*d.half.z && d.rate>0 && d.rate<=10,"door travel");
                done(in,"door");c->doors.push_back(d);
            }
            std::istringstream links(r.require("interior.access"));
            for(int i=0;i<s.capacity;++i){
                size_t index{};
                valid((links>>index) && index<c->doors.size(),"access");
                auto& d=c->doors[index];
                auto eye=s.seats[i];
                valid(eye.x*d.centre.x>0 && std::abs(eye.z-d.centre.z)<d.half.z,"seat "+std::to_string(i));
                c->access.push_back(int(index));
            }
            done(links,"access");
            for(int i=0;i<r.integer("interior.displays",1,16);++i){
                Interior::Display d{};
                std::istringstream in(r.require("interior.display."+std::to_string(i)));
                std::string page,unit,screen,sensor;
                in>>page;
                constexpr std::string_view pages[]={"flight","systems","map","rotor","fuel","altitude"};
                auto it=std::find(std::begin(pages),std::end(pages),page);
                valid(it!=std::end(pages),page);d.page=Interior::Page(it-pages);
                d.centre=position(in);
                in>>d.width>>d.height>>unit>>d.low>>d.high>>screen>>sensor>>d.period;
                done(in,page);
                valid((unit=="metric" || unit=="aviation") && d.width>.01f && d.width<3 && d.height>.01f && d.height<3 &&
                      d.low<d.high && d.period>=1 && d.period<=1000,page);
                d.metric=unit=="metric";d.slot=slot(screen);d.sensor=slot(sensor);
                c->screens.push_back(d);
            }
            for(int i=0;i<r.integer("interior.switches",0,32);++i){
                std::istringstream in(r.require("interior.switch."+std::to_string(i)));
                std::string key;in>>key;
                constexpr std::string_view labels[]={"bus","light","brighter","dimmer","zoom_in","zoom_out","orient","ack","engine","sas","pedal","hover"};
                auto it=std::find(std::begin(labels),std::end(labels),key);
                valid(it!=std::end(labels),key);
                c->switches.push_back({Switch(1+(it-labels)),position(in)});
                done(in,key);
            }
            a->interior=c;
        }
        s.aircraft=a;
    }
    serviceProfile(r,s,mission);
    s.assembly=std::make_shared<const Assembly>(std::move(graph));
    return s;
}
inline constexpr const char* roles[]={"mag","helmet","goggles","radio","compass","aid","water","dressing","tools","reflex","brake","grip","rifle","finder","uniform","vest","pack","fielduniform","fieldvest","fieldpack","ammobox","pressure","tourniquet","splint","seal","generic"};
static_assert(std::size(roles)==std::size(fixtureItems));
inline Store::Slot slot(const std::string& key) {
    static constexpr const char* slots[]={"none","ground","crate","cargo","head","eyes","radio","compass",
        "primary","observer","jacket","carrier","ruck","optic","muzzle","rail","well","trousers","gloves","boots","facewear"};
    for(size_t i=0;i<std::size(slots);++i) if(key==slots[i]) return Store::Slot(i);
    throw std::runtime_error("Unknown slot "+key);
}
inline Item behaviour(const std::string& name) {
    for(size_t i=0;i<std::size(roles);++i) if(name==roles[i]) return Item(i);
    throw std::runtime_error("Unknown item behaviour "+name);
}
struct InventoryCompiler {
    Definitions<ItemDefinition> table;
    std::shared_ptr<const std::vector<ItemDefinition>> definitions;
    explicit InventoryCompiler(const Catalog& c,bool visuals) {
        std::map<std::string,int> feeds;
        std::map<std::string,int> categories;
        auto category=[&](const std::string& name) {
            if(name.empty()) return 0;
            check(identifier(name),"Invalid equipment category "+name);
            return categories.try_emplace(name,int(categories.size()+1)).first->second;
        };
        for(auto& [id,r]:c.records) if(r.get("kind")=="item") {
            auto role=behaviour(r.get("role","generic"));
            auto flag=[&](const char* field) {
                auto v=r.require(field);
                check(v=="true" || v=="false",id+" invalid flag "+field);
                return v=="true";
            };
            ItemInfo prop{};
            prop.socket=slot(r.get("socket","none"));
            prop.grams=r.integer("grams",0,100000);
            if(r.values.contains("visual_contrast"))prop.visibility=float(r.number("visual_contrast",0,3));
            if(r.values.contains("hearing_gain"))prop.hearing=float(r.number("hearing_gain",0,3));
            prop.volume=r.integer("volume_dl",0,10000);
            if(r.values.contains("resistance")) prop.resistance=float(r.number("resistance",0,100));
            prop.equipmentOnly=r.values.contains("equipment_only") && flag("equipment_only");
            prop.droppable=!r.values.contains("droppable") || flag("droppable");
            if(r.values.contains("capacity_dl")) {
                prop.litres10=r.integer("capacity_dl",1,10000);
                prop.fetchTicks=r.integer("access_ticks",0,6000);
            }
            prop.category=category(r.get("category"));
            prop.acceptCategory=category(r.get("pouch_accepts"));
            if(r.values.contains("pouch_mounts")) prop.mounts=r.integer("pouch_mounts",0,256);
            if(prop.acceptCategory) prop.pieces=r.integer("pouch_count",1,4096);
            check(!r.values.contains("pouch_count") || prop.acceptCategory,id+" missing pouch_accepts");
            check(!(prop.mounts || prop.acceptCategory) || prop.litres10,id+" mount or pouch requires storage");
            check(!(prop.mounts && prop.acceptCategory),id+" nested mounts unsupported");
            if(r.values.contains("rounds")) prop.rounds=r.integer("rounds",1,AmmoStore::capacity);
            // Legacy roles supply defaults. Explicit components also work on plain items.
            prop.fitsWell=r.values.contains("fits_well") ? flag("fits_well") : role==Item::mag;
            prop.medicalOnly=r.values.contains("medical_only") ? flag("medical_only") : role==Item::aid;
            check(!prop.medicalOnly || prop.litres10>0,id+" medical container needs capacity");
            if(prop.fitsWell || role==Item::ammoBox) check(prop.rounds>0,id+" missing capacity");
            if(r.values.contains("treatments")) {
                std::istringstream list(r.require("treatments"));
                for(std::string key;list>>key;) {
                    auto action=behaviour(key);
                    check(supplyItem(action),id+" unknown medical function "+key);
                    prop.treatments|=1u<<unsigned(action);
                }
            } else if(supplyItem(role)) prop.treatments=1u<<unsigned(role);
            check(!prop.treatments || (!prop.litres10 && !prop.rounds && prop.socket==Store::none),
                  id+" consumable supplies must be loose items");
            prop.attachmentRecoil=role==Item::brake?.78f:role==Item::grip?.88f:1.f;
            if(r.values.contains("attachment_recoil")) {
                check(mount(prop.socket),id+" attachment requires a mount");
                prop.attachmentRecoil=float(r.number("attachment_recoil",0,4));
            }
            if(prop.socket==Store::primary) role=Item::rifle;
            if(prop.socket==Store::observer) role=Item::finder;
            check(role!=Item::rifle || prop.socket==Store::primary,id+" invalid weapon socket");
            if(role==Item::rifle || prop.rounds) {
                auto key=r.require("calibre");
                prop.calibre=Calibre(feeds.try_emplace(key,int(feeds.size())+1).first->second);
            }
            if(role==Item::rifle) {
                std::istringstream in(r.require("mounts"));
                for(std::string key;in>>key;) {
                    auto s=slot(key);
                    check(weaponSlot(s),id+" invalid weapon mount "+key);
                    prop.sockets|=bit(s);
                }
                check(prop.sockets & bit(Store::well),id+" requires magazine well");
                prop.interval=r.integer("interval_ticks",1,6000);
                auto& mech=prop.mechanism;
                auto feed=r.get("feeding","magazine");
                if(feed=="belt")mech.feed=Feed::belt;
                else if(feed=="internal")mech.feed=Feed::internal;
                else if(feed=="tube")mech.feed=Feed::tube;
                else if(feed=="single")mech.feed=Feed::single;
                else check(feed=="magazine",id+" unknown feed");
                mech.manual=r.values.contains("manual") && flag("manual");
                mech.sidearm=r.values.contains("sidearm") && flag("sidearm");
                if(r.values.contains("rpm"))mech.rpm=r.integer("rpm",60,6000);
                if(r.values.contains("cycle_ticks"))mech.cycle=r.integer("cycle_ticks",1,1000);
                if(r.values.contains("insert_ticks"))mech.insert=r.integer("insert_ticks",1,1000);
                if(r.values.contains("zero_step"))mech.zeroStep=r.integer("zero_step",1,500);
                if(r.values.contains("max_zero"))mech.maxZero=r.integer("max_zero",0,3000);
                if(r.values.contains("default_zero"))mech.initialZero=r.integer("default_zero",0,mech.maxZero);
                if(r.values.contains("lamp_power"))mech.lamp=float(r.number("lamp_power",0,100));
                if(r.values.contains("focus_zoom"))mech.focus=float(r.number("focus_zoom",1,3));
                if(r.values.contains("zoom"))mech.maxZoom=float(r.number("zoom",1,30));
                if(r.values.contains("recovery"))mech.recovery=float(r.number("recovery",0,.999));
                if(r.values.contains("yaw_kick"))mech.horizontal=float(r.number("yaw_kick",0,.2));
                if(r.values.contains("dispersion"))mech.spread=float(r.number("dispersion",0,.2));
                std::istringstream modes(r.get("modes","semi"));
                mech.count=0;
                for(std::string mode;modes>>mode;) {
                    check(mech.count<3,id+" too many modes");
                    int value=mode=="semi"?1:mode=="auto"?0:mode=="burst"?r.integer("burst_size",2,20):-1;
                    check(value>=0 && (!mech.manual || value==1),id+" invalid mode");
                    for(int i=0;i<mech.count;i++)check(mech.modes[i]!=value,id+" duplicate mode");
                    mech.modes[mech.count++]=value;
                }
                check(mech.count>0,id+" missing fire mode");
                prop.reload=r.integer("reload_ticks",30,6000);
                auto& fit=prop.fit;
                auto number=[&](std::string key,float& out,float lo,float hi) {
                    if(r.values.contains(key)) out=float(r.number(key,lo,hi));
                };
                auto anchor=[&](std::string key,Vec& point) {
                    number(key+"_x",point.x,-1,1);
                    number(key+"_y",point.y,-1,1);
                    number(key+"_z",point.z,-1,2);
                };
                anchor("stock",fit.stock); anchor("support",fit.support); anchor("rail",fit.rail);
                anchor("trigger",fit.trigger); anchor("mag_grip",fit.mag);
                number("sight_x",fit.sightX,-.25f,.25f);
                number("sight_y",fit.sightY,-.25f,.25f);
                number("muzzle_m",fit.barrel,.1f,3);
                number("extension_m",fit.extension,0,1);
                number("bore_y",fit.bore,-.5f,0);
                number("ready_side_m",fit.side,0,.5f);
                number("ready_drop_m",fit.drop,0,.5f);
                number("low_angle_rad",fit.angle,.05f,1.55f);
                number("raise_per_tick",fit.raise,.001f,1);
                number("lower_per_tick",fit.lower,.001f,1);
                number("aim_per_tick",fit.aim,.001f,1);
                if(r.values.contains("remove_remaining_pct")) fit.remove=r.integer("remove_remaining_pct",55,94);
                if(r.values.contains("insert_remaining_pct")) fit.insert=r.integer("insert_remaining_pct",6,45);
                if(r.values.contains("chamber_remaining_pct")) fit.chamber=r.integer("chamber_remaining_pct",0,44);
                check(!fit.chamber || (fit.chamber*prop.reload/100>0 &&
                      fit.chamber*prop.reload/100<fit.insert*prop.reload/100),id+" chamber must follow insertion");
                prop.recoilScale=float(r.number("recoil_scale",0,10));
                for(int a:{1,2}) {
                    auto& ammo=c.link(r,a==1?"ball":"tracer","ammunition");
                    prop.mass[a]=ammo.integer("grams",1,1000);
                    prop.speed[a]=float(ammo.number("speed_mps",1,3000));
                }
            }
            auto art=visuals && !r.get("model").empty()?modelPath(c,r):"";
            unsigned tools=0;
            std::istringstream capabilities(r.get("service_tools"));
            for(std::string name;capabilities>>name;) {
                constexpr std::string_view names[]={"","toolkit","field","materials","extinguisher","jack","mechanic"};
                auto it=std::find(std::begin(names),std::end(names),name);
                check(it!=std::end(names),id+" invalid service tool "+name);
                tools|=1u<<(it-std::begin(names));
            }
            check(!(tools&(1u<<unsigned(Tool::materials))) ||
                  (tools==(1u<<unsigned(Tool::materials)) && !prop.litres10 && !prop.rounds && prop.socket==Store::none),
                  id+" repair material must be a loose consumable");
            table.insert(id,{id,r.require("name"),art,role,prop,tools});
        }
        auto rows=std::make_shared<std::vector<ItemDefinition>>(std::move(table.rows));
        for(auto& d:*rows) d.data.name=d.name.c_str();
        definitions=rows;
    }
    std::shared_ptr<const StockPlan> compile(const Catalog& c,const Record& kit,const std::vector<infantry::Placement>& cast) const {
        auto plan=std::make_shared<StockPlan>();
        plan->definitions=definitions;
        plan->members=std::make_shared<const std::vector<infantry::Placement>>(cast);
        plan->soldier.resize(cast.size());
        plan->defaults.fill(-1);
        plan->crate.litres10=kit.integer("crate_dl",1,100000);
        auto item=[&](const std::string& field,Item role) {
            int h=table.find(c.link(kit,field,"item").id);
            check(definitions->at(h).role==role,kit.id+" wrong role for "+field);
            return h;
        };
        for(size_t i=0;i<std::size(roles);++i) {
            auto field=std::string("item.")+roles[i];
            if(!kit.get(field).empty()) plan->defaults[i]=item(field,Item(i));
        }
        if(kit.values.contains("wearer_slots")) {
            plan->wearer.sockets=0;
            std::istringstream fields(kit.require("wearer_slots"));
            for(std::string key;fields>>key;) {
                auto s=slot(key);
                check(loadout.accepts(s),kit.id+" invalid wearer slot "+key);
                plan->wearer.sockets|=bit(s);
            }
        }
        int rifle=plan->defaults[int(Item::rifle)];
        std::map<std::string,unsigned> handles;
        auto feed=[&](const std::string& name,const std::string& text) {
            auto& pattern=plan->feeds[name];
            std::istringstream in(text);
            for(std::string id;in>>id;) {
                if(id=="ball" || id=="tracer") {
                    check(rifle>=0,kit.id+" requires a rifle for feed aliases");
                    id=c.link(c.lookup(definitions->at(rifle).key,"item"),id,"ammunition").id;
                }
                else c.reference(kit.source("feed."+name),id);
                auto& r=c.lookup(id,"ammunition");
                if(!handles.contains(id)) {
                    check(handles.size()<65535,kit.id+" too many round types");
                    auto visible=r.get("visible","false");
                    check(visible=="true" || visible=="false",id+" invalid visibility");
                    plan->rounds.push_back({id,r.require("name"),r.integer("grams",1,1000),
                        float(r.number("speed_mps",1,3000)),visible=="true"?Ammo::tracer:Ammo::ball});
                    auto& q=plan->rounds.back();
                    q.projectileGrams=r.values.contains("projectile_g")?float(r.number("projectile_g",.01,q.grams)):float(q.grams);
                    if(r.values.contains("drag"))q.drag=float(r.number("drag",0,.01));
                    if(r.values.contains("wind_scale"))q.wind=float(r.number("wind_scale",0,5));
                    if(r.values.contains("pellets"))q.pellets=r.integer("pellets",1,32);
                    if(r.values.contains("cone"))q.cone=float(r.number("cone",0,.4));
                    if(r.values.contains("flight_ticks"))q.life=r.integer("flight_ticks",1,2000);
                    if(r.values.contains("contacts"))q.contacts=r.integer("contacts",0,4);
                    if(r.values.contains("graze"))q.graze=float(r.number("graze",0,.8));
                    if(r.values.contains("retention"))q.retention=float(r.number("retention",0,.95));
                    for(auto& [key,value]:r.values)if(key.starts_with("resistance.")){
                        auto it=std::find(std::begin(skinNames),std::end(skinNames),key.substr(11));
                        check(it!=std::end(skinNames),id+" unknown resistance material");
                        q.resistance[it-std::begin(skinNames)]=float(r.number(key,1,1e8));
                    }
                    handles.emplace(id,unsigned(plan->rounds.size()));
                }
                pattern.push_back(handles.at(id));
            }
            check(!pattern.empty(),kit.id+" empty feed "+name);
        };
        for(auto& [key,value]:kit.values) if(key.starts_with("feed.")) feed(key.substr(5),value);
        if(rifle>=0 && !plan->feeds.contains("default")) feed("default","ball");
        if(rifle>=0 && !plan->feeds.contains("box_tracer")) feed("box_tracer","tracer");
        std::map<std::string,int> entries;
        for(auto& [key,value]:kit.values) if(key.starts_with("stock."))
            entries.emplace(key.substr(6),int(entries.size()));
        for(auto& [key,value]:kit.values) {
            if(key.starts_with("supply.")) plan->supplies.push_back(table.find(c.link(kit,key,"item").id));
            if(key.starts_with("actor.")) {
                auto end=key.find('.',6);
                check(end!=key.npos,kit.id+" bad actor binding");
                auto index=numeric(key.substr(6,end-6),key,0,255);
                check(int(index)==index,key+" invalid actor index");
                auto role=behaviour(key.substr(end+1));
                int handle=item(key,role);
                for(size_t i=0;i<cast.size();++i) if(cast[i].issue==index)
                    plan->issue.try_emplace(RangeStock::host(int(i)),plan->defaults).first->second[int(role)]=handle;
            }
            if(!key.starts_with("stock.")) continue;
            std::string type,s,dest,extra;
            std::istringstream in(value);
            check(bool(in>>type>>s>>dest) && !(in>>extra),kit.id+" invalid "+key);
            int host=dest=="player"?Store::player:dest=="crate"?Store::supply:
                entries.contains(dest)?entries.at(dest):int(entries.size());
            check(host<int(entries.size()) && host!=int(plan->entries.size()),kit.id+" invalid parent at "+key);
            int h=type.find('.')==type.npos?plan->defaults[int(behaviour(type))]:table.find(type);
            check(h>=0,kit.id+" missing item for "+key);
            if(type.find('.')!=type.npos) c.reference(kit.source(key),definitions->at(h).key);
            plan->entries.push_back({h,{slot(s),host}});
        }
        for(int i=0;i<int(plan->soldier.size());++i) {
            auto prefix="issue."+std::to_string(cast[i].issue)+".";
            auto& row=plan->soldier[i];
            std::map<std::string,int> earlier;
            for(auto& [key,value]:kit.values) if(key.starts_with(prefix) && !value.empty()) {
                std::string type,s,dest,extra;
                std::istringstream in(value);
                check(bool(in>>type>>s>>dest) && !(in>>extra),kit.id+" invalid "+key);
                int owner=RangeStock::host(i);
                check(dest=="self" || earlier.contains(dest),kit.id+" missing earlier owner for "+key);
                int parent=dest=="self"?owner:earlier.at(dest);
                int h;
                if(type.find('.')==type.npos) {
                    auto& defs=plan->issue.contains(owner)?plan->issue.at(owner):plan->defaults;
                    h=defs[int(behaviour(type))];
                } else {
                    c.reference(kit.source(key),type);
                    h=table.find(type);
                }
                check(h>=0,kit.id+" missing item for "+key);
                earlier.emplace(key.substr(prefix.size()),int(row.size()));
                row.push_back({h,{slot(s),parent}});
            }
        }
        std::istringstream contents(kit.get("pouch"));
        for(std::string key;contents>>key;) {
            auto role=behaviour(key);
            check(supplyItem(role) && plan->defaults[int(role)]>=0,kit.id+" invalid pouch supply");
            plan->pouch.push_back(plan->defaults[int(role)]);
        }
        if(kit.values.contains("box_ball")) plan->ballCount=kit.integer("box_ball",0,AmmoStore::capacity);
        if(kit.values.contains("box_tracer")) plan->tracerCount=kit.integer("box_tracer",0,AmmoStore::capacity);
        for(size_t i=0;i<plan->entries.size();++i) {
            int parent=int(i);
            for(size_t depth=0;parent>=0;++depth) {
                check(depth<32,kit.id+" cyclic or too deep stock hierarchy");
                parent=plan->entries[parent].destination.host;
            }
        }
        return plan;
    }
};
inline bool flag(const Record&,const std::string&);
struct CharacterProfile {
    infantry::Human human;
    std::vector<Procedure> procedures;
    std::array<Item,5> supplies{Item::dressing,Item::pressure,Item::tourniquet,Item::splint,Item::seal};
    std::vector<infantry::Placement> cast;
    CharacterProfile(const Catalog& c,const Record& mission) {
        const auto& character=c.link(mission,"character","character");
        const auto& rig=c.link(character,"rig","skeleton");
        if(character.values.contains("body_kg")) human.massKg=float(character.number("body_kg",20,300));
        if(character.values.contains("boot_length_m")) human.bootLength=float(character.number("boot_length_m",.1,.6));
        if(character.values.contains("boot_width_m")) human.bootWidth=float(character.number("boot_width_m",.04,.3));
        // A legacy single length still overrides both segments on inherited presets.
        auto chain=[&](const char* legacy,const char* upper,const char* lower,float limit) {
            auto segment=[&](const char* key) {
                return float(rig.number(rig.values.contains(legacy)?legacy:key,.15,limit));
            };
            return infantry::Human::Chain{segment(upper),segment(lower)};
        };
        human.arm=chain("arm_m","upper_arm_m","forearm_m",.8f);
        human.leg=chain("leg_m","thigh_m","shin_m",.9f);
        auto dimension=[&](const char* key,float fallback,double lo,double hi) {
            return rig.values.contains(key)?float(rig.number(key,lo,hi)):fallback;
        };
        human.shoulderHalf=.5f*dimension("shoulder_span_m",2*human.shoulderHalf,.22,.65);
        human.hipHalf=.5f*dimension("hip_span_m",2*human.hipHalf,.1,.42);
        human.stature=dimension("height_m",human.stature,1.2,2.4);
        human.eyeHeight=dimension("eye_height_m",human.eyeHeight,.9,2.35);
        check(human.eyeHeight<human.stature,rig.id+" eye height must be below the crown");
        constexpr const char* names[]={"head","neck","chest","pelvis","upperarm","forearm","hand","thigh","shin","foot"};
        for(size_t i=0;i<human.hit.size();++i) {
            auto n=[&](std::string k,double min){return float(rig.number(std::string(names[i])+"."+k,min,2));};
            human.hit[i]={{n("x",-2),n("y",-2),n("z",-2)},{n("hx",.001),n("hy",.001),n("hz",.001)}};
        }
        const auto& med=mission.values.contains("provider.medical")?c.link(mission,"provider.medical","medical"):c.link(character,"medicine","medical");
        human.bloodLoss=float(med.number("blood_loss_scale",0,100));
        human.fracturePain=float(med.number("fracture_pain",0,1));
        human.tissuePain=float(med.number("tissue_pain",0,1));
        human.collapse=float(med.number("collapse_oxygen",0,.99));
        human.recover=float(med.number("recover_oxygen",human.collapse,1));
        human.debtLimit=float(med.number("debt_limit",.01,1000));
        human.recoveryTicks=med.integer("recovery_ticks",1,60000);
        constexpr const char* times[]={"dress_ticks","pressure_ticks","tourniquet_ticks","splint_ticks","seal_ticks"};
        for(size_t i=0;i<human.treatment.size();++i) human.treatment[i]=med.integer(times[i],1,60000);
        for(size_t i=0;i<supplies.size();++i) {
            std::string key=times[i]; key.replace(key.size()-5,5,"supply");
            if(med.values.contains(key)) supplies[i]=behaviour(med.require(key));
            check(supplyItem(supplies[i]),med.id+" invalid treatment supply "+key);
        }
        Treatments defaults;
        for(size_t i=0;i<supplies.size();++i) {
            auto action=defaults.values[i].action;
            std::string key=times[i]; key.replace(key.size()-5,5,"enabled");
            if(!med.values.contains(key) || flag(med,key))
                procedures.push_back({action,supplies[i],human.treatment[i]});
        }
        const auto& motion=c.link(character,"motion","animation");
        auto& gait=human.gait;
        auto tune=[&](const char* key,float& value,float low,float high) {
            if(motion.values.contains(key)) value=float(motion.number(key,low,high));
        };
        tune("accel_mps2",gait.acceleration,1,100);
        tune("brake_mps2",gait.brake,1,100);
        tune("air_mps2",gait.air,0,20);
        tune("reverse_scale",gait.reverse,.1f,1);
        tune("strafe_scale",gait.strafe,.1f,1);
        tune("crouch_mps",gait.crouched,.1f,10);
        tune("blend_per_tick",gait.response,.01f,1);
        tune("turn_limit_rad",gait.turnLimit,0,1.4f);
        tune("plant_weight",gait.plant,0,1);
        tune("view_bob_m",gait.cameraBob,0,.04f);
        tune("landing_dip_m",gait.landingDip,0,.08f);
        for(int band=0;band<4;band++) {
            auto key="skin_hz_"+std::to_string(band);
            if(motion.values.contains(key)) gait.rates[band]=motion.integer(key,1,100);
            if(band==3) continue;
            key="skin_range_m_"+std::to_string(band);
            if(motion.values.contains(key)) gait.ranges[band]=float(motion.number(key,.1,10000));
            check(!band || gait.ranges[band]>gait.ranges[band-1],motion.id+" skin distances must increase");
        }
        if(motion.values.contains("patrol_controls")) gait.patrolControls=motion.integer("patrol_controls",0,1)!=0;
        gait.enabled=motion.values.contains("walk_cycle_m");
        if(gait.enabled) {
            int i=0;
            for(std::string action:{"walk","jog","sprint","crouch","crawl"}) {
                gait.cycle[i]=float(motion.number(action+"_cycle_m",.2,4));
                gait.clearance[i]=float(motion.number(action+"_lift_m",0,.4));
                if(i<3) gait.pace[i]=float(motion.number(action+"_speed_mps",.1,20));
                ++i;
            }
            check(gait.pace[0]<gait.pace[1] && gait.pace[1]<gait.pace[2],motion.id+" gaits need ascending speeds");
            if(motion.values.contains("patrol_low_ready")) gait.patrolLow=motion.integer("patrol_low_ready",0,1)!=0;
            tune("weight_shift_m",gait.shift,0,.10f);
            tune("hip_swing_rad",gait.hipTurn,0,.35f);
            tune("rifle_brace_rad",gait.brace,0,.8f);
            gait.twist=float(motion.number("shoulder_swing_rad",0,.3));
            gait.slope=float(motion.number("slope_limit_rad",0,.8));
        }
        human.stride=float(motion.number("stride_m",.05,1));
        human.lift=float(motion.number("lift_m",0,.5));
        human.bob=float(motion.number("bob_m",0,.25));
        human.sway=float(motion.number("sway_m",0,.25));
        const auto& team=c.link(mission,"roster","roster");
        if(motion.values.contains("stride_ticks")) human.strideTicks=motion.integer("stride_ticks",10,300);
        if(motion.values.contains("stance_width_m")) human.stanceWidth=float(motion.number("stance_width_m",.05,.6));
        if(motion.values.contains("scan_scale")) human.scanScale=float(motion.number("scan_scale",0,2));
        if(team.values.contains("guard_yaw_rad")) human.guardYaw=float(team.number("guard_yaw_rad",-6.29,6.29));
        if(team.values.contains("patrol_yaw_rad")) human.patrolYaw=float(team.number("patrol_yaw_rad",-6.29,6.29));
        if(team.values.contains("patrol_steps")) human.steps=team.integer("patrol_steps",2,400);
        auto faction=[&](std::string key){
            auto relation=c.link(team,key,"faction").require("relation");
            check(relation=="friendly" || relation=="hostile",team.id+" unsupported relation");
            return relation=="friendly"?Subject::friendly:Subject::hostile;
        };
        using namespace infantry;
        bool enabled=mission.get("actors")=="true";
        bool casualties=mission.get("casualty","true")=="true";
        std::set<int> ids;
        for(auto& [key,value]:team.values) if(key.starts_with("member.") && key.ends_with(".id")) {
            auto prefix=key.substr(0,key.size()-2);
            int id=team.integer(key,1,2147483647);
            check(ids.insert(id).second && ids.size()<=256,team.id+" repeated ID or too many members");
            auto mode=team.require(prefix+"behaviour");
            check(mode=="patrol" || mode=="guard" || mode=="casualty",team.id+" unknown behaviour "+mode);
            auto role=mode=="patrol"?Role::patrol:mode=="guard"?Role::guard:Role::casualty;
            Vec feet{float(team.number(prefix+"x",-100000,100000)),0,float(team.number(prefix+"z",-100000,100000))};
            if(team.values.contains(prefix+"y")) feet.y=float(team.number(prefix+"y",-100,500));
            float yaw=float(team.number(prefix+"yaw",-6.29,6.29));
            auto subject=faction(prefix+"faction");
            int issue=team.integer(prefix+"issue",0,255);
            if(enabled && (casualties || role!=Role::casualty))
                cast.push_back({PersistentId(id),role,role==Role::casualty?Subject::dead:subject,{feet,yaw},issue});
        }
        // Read version-one packs into the same instance list.
        if(ids.empty() && team.values.contains("patrol_x")) {
            auto point=[&](std::string key) {
                return Vec{float(team.number(key+"_x",-500,500)),0,float(team.number(key+"_z",-500,500))};
            };
            int count=enabled?(team.values.contains("mobile_count")?team.integer("mobile_count",0,2):2):0;
            if(count) cast.push_back({1,Role::patrol,faction("patrol_faction"),{point("patrol"),human.patrolYaw},0});
            if(count==2) cast.push_back({2,Role::guard,faction("guard_faction"),{point("guard"),human.guardYaw},1});
            if(count==2 && casualties) cast.push_back({3,Role::casualty,Subject::dead,{point("casualty"),0},2});
        }
    }

};
inline bool flag(const Record& r,const std::string& key) {
    auto v=r.require(key);
    check(v=="true" || v=="false",r.id+" invalid "+key);
    return v=="true";
}
inline void objects(const Catalog& c,const Record& world,SessionAssets& paths) {
    std::map<std::string,int> indices;
    static const std::map<std::string,unsigned> flags{{"hinged",hinged},{"movable",movable},{"graspable",graspable},
        {"portable",portable},{"pushable",pushable},{"pullable",pullable},{"throwable",throwable},
        {"two_hands",twoHands},{"droppable",droppable}};
    for(auto& [k,v]:world.values) if(k.starts_with("object.")) {
        auto& r=c.link(world,k,"object");
        auto pos=[&](std::string field){return float(r.number(field,-500,500));};
        auto half=[&](std::string field){return float(r.number(field,.01,25));};
        PhysicalObject o{{pos("x"),pos("y"),pos("z")},{half("hx"),half("hy"),half("hz")}};
        o.skin=impactRole(r.get("impact","automatic"));
        o.kg=float(r.number("kg",.01,100000));
        o.friction=float(r.number("friction",0,5));
        std::istringstream in(r.require("flags"));
        for(std::string token;in>>token;) {
            check(flags.contains(token),r.id+" invalid capability "+token);
            o.flags|=flags.at(token);
        }
        if(o.has(hinged)) {
            o.pivot=o.center-Vec{o.half.x,0,0};
            o.high=float(r.number("limit_rad",.01,3.14));
            o.locked=flag(r,"locked"); o.latched=flag(r,"latched");
            o.rotate(float(r.number("angle_rad",0,o.high+.000001)));
        } else o.sleeping=true;
        if(!r.get("support").empty()) {
            check(indices.contains(r.get("support")),r.id+" needs an earlier support in "+world.id);
            o.support=indices.at(r.get("support"));
        }
        indices.emplace(k.substr(7),int(paths.objects.size()));
        paths.objects.push_back(o);
    }
}
inline std::shared_ptr<const MissionProgram> readProgram(const Catalog& c,const Record& mission) {
    auto& id=mission.id;
    if(!mission.get("script").empty()) {
        auto program=std::make_shared<MissionProgram>();
        program->name=id;
        program->observer=mission.values.contains("observer") && flag(mission,"observer");
        check(!program->observer || (mission.get("campaign_slots")!="true" && mission.get("network_slots").empty()),
              id+" scripted observation is local and cannot save");
        check(!program->observer || !mission.values.contains("progress_version"),id+" observers cannot store progress");
        if(mission.values.contains("progress_version"))
            program->version=mission.integer("progress_version",0,1000000);
        if(mission.values.contains("save_seconds"))
            program->saveSeconds=mission.integer("save_seconds",1,3600);
        std::uintmax_t remaining=1024*1024;
        auto read=[&](const std::string& field) {
            fs::path file=resource(c,mission,field);
            auto bytes=fs::file_size(file);
            check(file.extension()==".js" && bytes<=remaining,id+" expected .js sources within 1 MiB");
            remaining-=bytes;
            std::ifstream input(file,std::ios::binary);
            std::string text(size_t(bytes),'\0');
            check(bool(input.read(text.data(),std::streamsize(bytes))) && text.find('\0')==text.npos,
                  id+" invalid script "+field);
            return text;
        };
        program->source=read("script");
        for(auto& [field,value]:mission.values) if(field.starts_with("module.")) {
            auto key=field.substr(7);
            check(!key.empty() && key!="main.js" && key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")==key.npos &&
                  program->modules.size()<64,id+" invalid module "+key);
            program->modules.emplace(key,read(field));
        }
        return program;
    }
    return {};
}
#include "emission_content.hpp"
// Preset links are resolved once, including relative ownership on overrides.
// Keep the heavy density allocation out of catalogue discovery.
inline VolumeProfile compileVolume(const Record& r) {
    VolumeProfile v;
    v.enabled=flag(r,"enabled");
    v.seed=r.integer("seed",0,2147483647);
    v.steps=r.integer("samples",8,48);
    v.base=float(r.number("base_m",-10000,30000));
    v.height=float(r.number("thickness_m",20,8000));
    v.period=float(r.number("repeat_m",256,64000));
    v.coverage=float(r.number("coverage",0,1));
    v.extinction=float(r.number("extinction_per_m",0,1));
    v.drift=float(r.number("drift",0,8));
    v.range=float(r.number("range_m",100,50000));
    v.mistLevel=float(r.number("mist_level_m",-10000,30000));
    v.mistHeight=float(r.number("mist_height_m",1,4000));
    v.mistExtinction=float(r.number("mist_extinction_per_m",0,.5));
    v.shadow=float(r.number("shadow",0,1));
    v.scattering=float(r.number("multiple_scattering",0,1));
    v.detail=float(r.number("detail",0,1));
    return v;
}
// Menu packages and playable missions bind exactly the same audio and
// emitter records. A preview has no inventory to resolve ammunition for.
inline void presentationProfiles(const Catalog& c,const Record& mission,SessionAssets& paths,const StockPlan& stock) {
    auto setting=[](const Record& r,const std::string& key,float& field,double lo,double hi) {
        if(r.values.contains(key)) field=float(r.number(key,lo,hi));
    };
    auto& audio=c.link(mission,"audio","audio");
    setting(audio,"distance_rolloff",paths.rolloff,0,1);
    setting(audio,"air_absorption",paths.absorption,0,1);
    constexpr const char* cues[]={"shot","release","insert","click","thud","ring","step","blast"};
    for(size_t i=0;i<paths.levels.size();++i) paths.levels[i]=float(audio.number(cues[i],0,4));
    auto& fx=c.link(mission,"effects","effects");
    setting(fx,"size_scale",paths.sizeScale,.01,10);
    setting(fx,"opacity_scale",paths.opacityScale,0,1);
    constexpr const char* counts[]={"blast_smoke","blast_dust","blast_debris","impact_count"};
    for(size_t i=0;i<paths.particles.size();++i) paths.particles[i]=fx.integer(counts[i],0,256);
    compileEmitters(paths.emitters,c,fx,mission,stock,paths.particles[3]);
}
// Both preview and live subjects use the same skin partitions. Gameplay
// frames are semantic roles. Descendants inherit their closest mapped frame.
inline void dress(const Record& person,model::Instance& instance) {
    static constexpr const char* slots[]={"body","uniform","base","field","vest","pack","helmet","glasses","radio","head","hands"};
    bool hasHead=false,selected=false;
    for(auto& material:instance.asset->materials) {
        auto name=person.get("wear."+material.name,"body");
        if(name=="optional") {instance.layers.push_back(0);continue;}
        auto slot=std::find(std::begin(slots),std::end(slots),name);
        check(slot!=std::end(slots),person.id+" unknown clothing slot "+name);
        auto layer=1u<<unsigned(slot-slots);
        if(layer==model::head) {
            hasHead=true;
            if(material.name!=person.get("head_style",material.name)) layer=0;
            else {check(!selected,person.id+" duplicate visible head");selected=true;}
        }
        instance.layers.push_back(layer);
    }
    check(!hasHead || selected,person.id+" missing head material");
    if(person.values.contains("build_scale")) instance.build=float(person.number("build_scale",.85,1.15));
}
inline void wardrobe(const Catalog& c,const Record& mission,SessionAssets& paths,bool visuals) {
    auto& person=c.link(mission,"character","character");
    if(person.get("model").empty()) return;
    auto& art=c.link(person,"model","model");
    if(!visuals) return;
    auto& rig=c.link(person,"rig","skeleton");
    auto& suit=paths.wearer;
    suit.asset=c.modelFor(art.id).asset;
    auto& a=*suit.asset;
    dress(person,suit);
    check(a.skins.size()==1 && a.skins[0].joints.size()<=256,art.id+" needs a single live skeleton with up to 256 joints");
    static constexpr const char* roles[]={"hips","chest","head","left_thigh","right_thigh",
        "left_shin","right_shin","left_foot","right_foot","left_arm","right_arm",
        "left_forearm","right_forearm","left_hand","right_hand","spine","ribs","neck","left_shoulder","right_shoulder"};
    std::vector<int> role(a.nodes.size(),-1);
    for(int k=0;k<int(std::size(roles));k++) {
        auto name=rig.get(std::string("bone.")+roles[k]);
        if(k>=15 && name.empty()) continue;
        auto it=std::find_if(a.nodes.begin(),a.nodes.end(),[&](auto& node){return node.name==name;});
        check(it!=a.nodes.end() && role[it-a.nodes.begin()]<0,art.id+" missing or duplicate rig role "+roles[k]);
        role[it-a.nodes.begin()]=k;
    }
    // Resolve optional finger chains once in bind space. Each joint bends
    // about its own pivot, inheriting the previous knuckle's rotation.
    auto& skeleton=paths.skeleton;
    float curl=rig.values.contains("grip_curl_rad") ? float(rig.number("grip_curl_rad",0,1.5)) : 0;
    if(curl>0)skeleton.palm=float(rig.number("palm_m",.01,.2));
    for(auto id:a.skins[0].joints) {
        auto node=id;
        auto index=unsigned(paths.skeleton.joints.size());
        auto bind=model::product(a.nodes[id].world,a.skins[0].inverseBind[index]);
        for(unsigned i=0;i<16;i++) if(std::abs(bind[i]-float(i%5==0))>1e-5f) {
            paths.skeleton.corrections.push_back({index,bind});
            break;
        }
        while(id!=model::none && role[id]<0) id=a.nodes[id].parent;
        int k=id==model::none?0:role[id];
        Vec origin=id==model::none ? Vec{} : model::point(a.nodes[id].world,{});
        if(k==1 || k>=15) {k=1;origin={0,float(rig.number("chest_anchor_m",0,3)),0};}
        if(k==2) origin={0,float(rig.number("head_anchor_m",0,3)),0};
        if(k==7 || k==8) origin.y=float(rig.number("sole_m",0,.5));
        if(id!=model::none) paths.skeleton.anchors[k]=origin;
        paths.skeleton.joints.push_back({unsigned(k)});
        if(curl>0 && (k==13 || k==14) && node!=id){
            float angle=k==13?curl:-curl;
            float c=std::cos(angle),s=std::sin(angle);
            model::Matrix grip{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            for(;node!=id;node=a.nodes[node].parent){
                Vec v=model::point(a.nodes[node].world,{});
                model::Matrix rotation{c,s,0,0,-s,c,0,0,0,0,1,0,
                    v.x*(1-c)+v.y*s,v.y*(1-c)-v.x*s,0,1};
                grip=model::product(rotation,grip);
            }
            skeleton.fingers.push_back({index,grip[0],grip[1],grip[12],grip[13]});
        }
    }
}
// Select once for all views. Validate the whole calendar even when a fixed
// preset overrides it, so a later mission date cannot reveal a bad month.
inline Broadleaf broadleafAtStart(const Record& forest,int month) {
    auto parse=[&](const std::string& name) {
        if(name=="summer") return Broadleaf::summer;
        if(name=="autumn") return Broadleaf::autumn;
        check(name=="bare",forest.id+" broadleaf must be bare, summer or autumn, got "+name);
        return Broadleaf::bare;
    };
    auto phase=Broadleaf::bare;
    if(forest.values.contains("broadleaf_calendar")) {
        std::istringstream months(forest.require("broadleaf_calendar"));
        const auto error=forest.id+" broadleaf_calendar needs 12 phases from January to December";
        std::string name;
        for(int i=1;i<=12;++i) {
            check(bool(months>>name),error);
            auto value=parse(name);
            if(i==month) phase=value;
        }
        check(!(months>>name),error);
    }
    return forest.values.contains("broadleaf")?parse(forest.get("broadleaf")):phase;
}
// Resolve names once for every view, including Creator and menu missions.
// A mission may change the sea state without replacing its map or survey.
inline WaterMotion waterMotion(const Record& record) {
    auto mode=record.get("water_motion","legacy");
    if(mode=="legacy") return WaterMotion::legacy;
    if(mode=="weather") return WaterMotion::weather;
    if(mode=="glass") return WaterMotion::glass;
    if(mode=="calm") return WaterMotion::calm;
    if(mode=="breeze") return WaterMotion::breeze;
    if(mode=="moderate") return WaterMotion::moderate;
    if(mode=="chop") return WaterMotion::chop;
    throw std::runtime_error(record.id+".water_motion expected legacy, weather, glass, calm, breeze, moderate or chop, got "+mode);
}
struct Mission {
    std::shared_ptr<const sim::Plan> simulation;
    std::shared_ptr<const PackageLock> lock;
    CampaignProfile campaign;
    bool campaignSlots{};
    CharacterProfile people;
    std::string id,name,world;
    Scene::Layout layout{};
    SessionAssets paths;
    float hour{},rate{},azimuth{},x{},z{},heading{};
    Climate climate;
    bool actors{},casualty{},noclip{},deformable{};
    float flightMultiplier=25;
    std::shared_ptr<const std::vector<World::Order>> timeline;
    std::array<SoilProfile,12> soils{};
    VehicleSpec chassis;
    std::shared_ptr<const ResponsePlan> response;
    bool hasVehicle=false;
    struct Placement {
        std::shared_ptr<const VehicleSpec> config;
        float x,z,lift,yaw;
        int tow=-1;
    };
    std::vector<Placement> fleet;
    std::array<std::string,std::size(roles)> names;
    std::shared_ptr<const StockPlan> stock;
    std::shared_ptr<const MissionProgram> script;
    std::shared_ptr<const Reinforcements> replacements;
    ControlPolicy control;
    bool allowHandover{};
    lan::Visibility visibility;
    std::vector<int> slots;
    int snapshotTicks=5,smoothingTicks=5;
    bool prediction=true;
    Mission(const Catalog& c,const Record& mission,const InventoryCompiler& equipment,bool visuals) : people(c,mission) {
        wardrobe(c,mission,paths,visuals);
        id=mission.id; name=mission.require("name");
        auto flight=mission.get("noclip","false");
        check(flight=="true" || flight=="false",id+" invalid noclip flag");
        noclip=flight=="true";
        if(mission.values.contains("noclip_max_multiplier"))
            flightMultiplier=float(mission.number("noclip_max_multiplier",1,5000));
        script=readProgram(c,mission);
        check(script || mission.get("observer","false")=="false",id+" scripted observation needs a mission script");
        if(mission.values.contains("campaign_slots")) campaignSlots=flag(mission,"campaign_slots");
        if(mission.values.contains("campaign_seconds")) campaign.seconds=mission.integer("campaign_seconds",1,86400);
        if(mission.values.contains("campaign_offline_environment"))
            campaign.offlineEnvironment=flag(mission,"campaign_offline_environment");
        if(mission.values.contains("campaign_run_empty")) campaign.runEmpty=flag(mission,"campaign_run_empty");
        hour=float(mission.number("hour",0,24));
        rate=float(mission.number("hours_per_second",0,24));
        // Each timestamp may set both independent switches. Compile once,
        // then replay advances a cursor without interpreting strings per tick.
        using Order=World::Order;
        std::map<std::pair<int,Order::Target>,bool> schedule;
        for(auto& [k,cmd]:mission.values) if(k.starts_with("at.") && !cmd.empty()) {
            auto t=numeric(k.substr(3),k,0,2147483647);
            check(int(t)==t,id+" fractional tick "+k);
            std::istringstream words(cmd);
            for(std::string op;words>>op;) {
                std::string value;
                words>>value;
                bool actorsCommand=op=="infantry" && (value=="on" || value=="off");
                bool freezeCommand=op=="simulation" && (value=="run" || value=="freeze");
                auto target=actorsCommand?Order::infantry:Order::simulation;
                check((actorsCommand || freezeCommand) &&
                      schedule.emplace(std::make_pair(int(t),target),value=="on" || value=="run").second,
                      id+" invalid or conflicting mission order "+k);
            }
        }
        if(!schedule.empty()) {
            auto sorted=std::make_shared<std::vector<Order>>();
            for(auto& [key,enabled]:schedule) sorted->push_back({key.second,key.first,enabled});
            timeline=sorted;
        }
        // An explicit empty issue keeps host identities and suppresses the
        // diagnostic fallback inventory. No weapon or ammo records are needed.
        const Record empty{mission.id,{{"crate_dl","1"}},{}};
        auto& kit=mission.get("provider.loadout")=="disabled"?empty:c.link(mission,"loadout","loadout");
        actors=flag(mission,"actors") && !people.cast.empty();
        if(mission.values.contains("player_handover")) allowHandover=flag(mission,"player_handover");
        visibility.mode=lan::Visibility::parse(mission.get("network_visibility","fog"));
        if(mission.values.contains("public_objective")) visibility.objective=flag(mission,"public_objective");
        if(mission.values.contains("return_seconds")) control.reserveSeconds=mission.integer("return_seconds",0,86400);
        if(mission.values.contains("substitute_seconds")) control.substituteSeconds=mission.integer("substitute_seconds",-1,86400);
        if(mission.values.contains("emergency_control")) control.emergency=flag(mission,"emergency_control");
        if(mission.values.contains("gm_control")) control.gameMaster=flag(mission,"gm_control");
        if(mission.values.contains("snapshot_ticks")) snapshotTicks=mission.integer("snapshot_ticks",1,20);
        smoothingTicks=mission.values.contains("smoothing_ticks") ? mission.integer("smoothing_ticks",0,25) : snapshotTicks;
        if(mission.values.contains("predict_movement")) prediction=flag(mission,"predict_movement");
        if(!mission.get("network_slots").empty() && actors) {
            std::istringstream ids(mission.require("network_slots"));
            for(std::string token;ids>>token;) {
                int id{};
                auto [end,error]=std::from_chars(token.data(),token.data()+token.size(),id);
                check(error==std::errc{} && end==token.data()+token.size() && id>0 &&
                      std::find(slots.begin(),slots.end(),id)==slots.end() &&
                      std::any_of(people.cast.begin(),people.cast.end(),[&](auto& p){return int(p.id)==id;}),
                      mission.id+" invalid network slot "+token);
                slots.push_back(id);
            }
        }
        paths.perception=ai::compilePlan(c,mission,people.cast);
        if(mission.values.contains("respawn_ticks")){
            check(flag(mission,"actors") && !campaignSlots && mission.get("network_slots").empty() && !paths.perception.decisions.respawn &&
                  !people.cast.empty() && paths.perception.enabled,id+" individual replacements require a local roster with perception, without campaign slots or round reset");
            auto rules=std::make_shared<Reinforcements>();
            rules->delay=mission.integer("respawn_ticks",1,60000);
            rules->retry=mission.integer("spawn_retry_ticks",1,6000);
            rules->body=mission.integer("corpse_ticks",rules->delay,360000);
            rules->abandoned=mission.integer("abandoned_ticks",rules->body,360000);
            rules->assist=mission.integer("assist_ticks",1,360000);
            rules->credit=mission.integer("kill_credit_ticks",rules->assist,360000);
            rules->kill=mission.integer("enemy_points",0,1000);
            rules->penalty=mission.integer("friendly_penalty",0,1000);
            rules->exclusion=float(mission.number("enemy_clearance_m",0,10000));
            rules->surrender=flag(mission,"allow_give_up");
            for(int team:{0,1}){
                auto& row=rules->spawns[team];
                std::istringstream input(mission.require(team?"hostile_spawns":"friendly_spawns"));
                Vec v;
                while(input>>v.x){
                    check(bool(input>>v.z) && std::abs(v.x)<100000 && std::abs(v.z)<100000 && row.size()<256,id+" invalid spawn coordinate");
                    row.push_back(v);
                }
                check(input.eof() && !row.empty(),id+" missing team spawn positions");
            }
            for(auto& member:people.cast)check(member.subject==Subject::friendly || member.subject==Subject::hostile,id+" expected two active teams");
            replacements=rules;
        }
        stock=equipment.compile(c,kit,people.cast);
        assemble(c,c.link(mission,"character","character"),mission,paths,*stock,visuals);
        for(size_t i=0;i<names.size();++i) if(stock->defaults[i]>=0) names[i]=stock->definitions->at(stock->defaults[i]).name;
        auto& w=c.link(mission,"world","world");
        world=w.id;
        paths.packaged=true;
        if(!w.get("targets").empty()) paths.targets=structure(c.link(w,"targets","structure"));
        if(!w.get("obstacles").empty()) paths.obstacles=structure(c.link(w,"obstacles","structure"));
        auto setting=[](const Record& r,const std::string& key,float& field,double lo,double hi) {
            if(r.values.contains(key)) field=float(r.number(key,lo,hi));
        };
        setting(w,"road_start_z",paths.roadStart,-480,480);
        setting(w,"road_bend_m",paths.bend,-7,7);
        setting(w,"road_secondary_m",paths.secondary,-3,3);
        setting(w,"road_extension_m",paths.extension,-4,4);
        setting(w,"ditch_depth_m",paths.ditch,0,1);
        setting(w,"rut_depth_m",paths.rut,0,.5);
        setting(w,"stream_width_m",paths.streamWidth,1,50);
        objects(c,w,paths);
        auto& ground=mission.values.contains("provider.surfaces")?c.link(mission,"provider.surfaces","surfaces"):c.link(w,"surfaces","surfaces");
        for(size_t i=0;i<soils.size();++i) {
            auto get=[&](std::string k,double hi){return float(ground.number(std::string(surfaceNames[i])+"."+k,0,hi));};
            soils[i]={get("depth_m",4),get("moisture",1),get("strength_kpa",100000),get("grip",5),get("drag",5)};
        }
        const auto sky=weatherProvider(c,mission);
        if(mission.values.contains("provider.volumetrics")) {
            if(mission.get("provider.volumetrics")!="disabled")
                paths.volume=compileVolume(c.link(mission,"provider.volumetrics","volume_profile"));
        } else if(sky.get("volumetrics","disabled")!="disabled")
            paths.volume=compileVolume(c.link(sky,"volumetrics","volume_profile"));
        float rain=0;
        setting(sky,"wetness",rain,0,1);
        if(rain>0) for(auto& soil:soils) {
            float added=(1-soil.moisture)*rain;
            soil.moisture+=added;
            soil.strength*=1-.75f*added;
            soil.drag*=1+1.8f*added;
            soil.grip*=1-.2f*rain;
        }
        paths.wind={float(sky.number("wind_x",-100,100)),0,float(sky.number("wind_z",-100,100))};
        check(sky.values.contains("calendar_year") || (!sky.values.contains("latitude_deg") &&
              !sky.values.contains("longitude_deg") && !sky.values.contains("moon_gain")),id+" lunar settings require calendar_year");
        if(sky.values.contains("calendar_year")) {
            setting(sky,"latitude_deg",climate.latitude,-90,90);
            setting(sky,"longitude_deg",climate.longitude,-180,180);
            setting(sky,"moon_gain",climate.moonGain,0,4);
            auto& m=climate;
            m.clock={sky.integer("calendar_year",1900,9900),sky.integer("calendar_month",1,12),
                     sky.integer("calendar_day",1,31),hour,rate};
            check(m.clock.start().ok(),id+" invalid calendar date");
            if(sky.values.contains("warmest_day")) m.peakDay=sky.integer("warmest_day",1,366);
            setting(sky,"daylight_swing_h",m.daySwing,-10,10);
            if(mission.get("provider.weather")=="disabled") {
                paths.skyOnly=std::make_shared<const Climate>(m);
                m={};
            }
        }
        if(climate.clock.year) {
            auto& m=climate;
            m.breezeX=paths.wind.x;
            m.breezeZ=paths.wind.z;
            if(sky.values.contains("weather_side")) m.side=sky.integer("weather_side",4,32);
            if(sky.values.contains("thaw_surface")) m.thaw=surfaceNamed(sky.require("thaw_surface"));
            setting(sky,"mean_c",m.mean,-80,80);
            setting(sky,"annual_c",m.annual,0,60);
            setting(sky,"diurnal_c",m.daily,0,40);
            setting(sky,"lapse_c_m",m.lapse,0,.05);
            setting(sky,"south_c",m.gradient,-40,40);
            setting(sky,"canopy_mm",m.interception,0,50);
            setting(sky,"storage_mm",m.capacity,1,2000);
            setting(sky,"intake_mm_h",m.infiltration,0,500);
            setting(sky,"drain_mm_h",m.drain,0,500);
            setting(sky,"evap_mm_h",m.evaporation,0,50);
            setting(sky,"rain_softening",m.rainSoftening,0,1);
            setting(sky,"rut_fill",m.rutFill,0,1);
            setting(sky,"pond_mm",m.pool,0,500);
            setting(sky,"snow_ratio",m.snowRatio,1,40);
            setting(sky,"solar_melt_mm_h",m.solarMelt,0,20);
            setting(sky,"melt_mm_c_h",m.melt,0,20);
            setting(sky,"freeze_mm_c_h",m.freeze,0,20);
            setting(sky,"freeze_c",m.freezingPoint,-20,10);
            setting(sky,"drift",m.drift,0,1);
            setting(sky,"initial_snow_mm",m.initialSnow,0,5000);
            setting(sky,"initial_pond_mm",m.initialWater,0,500);
            setting(sky,"initial_saturation",m.initialMoisture,0,1);
            setting(sky,"pack_kpa",m.packPressure,1,5000);
            for(size_t i=0;i<surfaceNames.size();++i) {
                m.permeability[i]=soils[i].depth>0 ? 1.f : 0.f;
                setting(sky,std::string("canopy.")+surfaceNames[i],m.canopy[i],0,1);
                setting(sky,std::string("intake.")+surfaceNames[i],m.permeability[i],0,5);
            }
            for(auto& [key,value]:sky.values) if(key.starts_with("front.") && key.ends_with(".radius_m")) {
                auto k=key.substr(0,key.size()-8);
                check(m.fronts.size()<16,id+" too many fronts");
                auto read=[&](const char* field,float lo,float hi){return float(sky.number(k+field,lo,hi));};
                m.fronts.push_back({read("x",-1e6,1e6),read("z",-1e6,1e6),read("vx",-100,100),read("vz",-100,100),
                    read("radius_m",1,1e6),read("mm_h",0,500),read("cooling_c",-80,80),
                    read("repeat_h",0,100000),read("start_h",0,100000)});
            }
            std::ostringstream source;
            for(auto r:{&sky,&ground,&mission}) for(auto& [key,value]:r->values) source<<key<<'='<<value<<'\n';
            std::istringstream bytes(source.str());
            m.revision=island::revisionOf(bytes);
        }
        setting(sky,"storm_visibility_m",paths.stormVisibility,10,1000000);
        if(sky.values.contains("snowflakes")) paths.snowflakes=sky.integer("snowflakes",0,4096);
        if(sky.values.contains("overcast")) paths.overcast=float(sky.number("overcast",0,1));
        paths.exposure=float(sky.number("exposure",.01,10));
        azimuth=float(sky.number("azimuth_rad",-6.29,6.29));
        if(mission.values.contains("exact_ammo"))paths.exactAmmo=flag(mission,"exact_ammo");
        if(mission.values.contains("flare_shadows")) paths.flareShadows=flag(mission,"flare_shadows");
        presentationProfiles(c,mission,paths,*stock);
        auto& ui=c.link(mission,"interface","interface");
        constexpr const char* labels[]={"head","eyes","radio","compass","jacket","carrier","ruck","trousers","gloves","boots","facewear"};
        for(size_t i=0;i<paths.labels.size();++i) {
            auto label=ui.get(std::string(labels[i])+"_label",paths.labels[i]);
            check(!label.empty() && label.size()<=40,ui.id+" invalid slot label");
            paths.labels[i]=label;
        }
        constexpr const char* colours[]={"white","dim","accent","edge","base","row","over","focus"};
        for(size_t i=0;i<paths.palette.size();++i) paths.palette[i]=ui.integer(colours[i],0,0xffffff);
        x=float(mission.number("spawn_x",-100000,100000)); z=float(mission.number("spawn_z",-100000,100000));
        heading=float(mission.number("heading_rad",-6.29,6.29));
        static const std::map<std::string,Scene::Layout> layouts{
            {"track",Scene::Layout::track},{"flat",Scene::Layout::flat},{"grid",Scene::Layout::grid},{"depot",Scene::Layout::depot},{"range",Scene::Layout::range},
            {"finland",Scene::Layout::finland},{"island",Scene::Layout::island}};
        auto key=w.require("layout");
        check(layouts.contains(key),world+" unsupported layout "+key);
        layout=layouts.at(key);
        // Soil needs a contact area. A calendar alone also enables weather
        // on a flat floor, but cannot turn that floor into deformable ground.
        deformable=layout==Scene::Layout::grid || layout==Scene::Layout::finland;
        if(layout==Scene::Layout::flat) {
            auto& f=paths.floor;
            setting(w,"extent_m",f.extent,4,5000);
            if(w.values.contains("grid_minor_m") || w.values.contains("grid_major_m")) {
                f.minor=float(w.number("grid_minor_m",.1,100));
                f.major=float(w.number("grid_major_m",.1,1000));
                check(f.major>f.minor,w.id+" grid_major_m must exceed grid_minor_m");
            }
            if(w.values.contains("bank_height_m")) {
                auto aligned=[&](const char* name,int lo,int hi,int step) {
                    int n=w.integer(name,lo,hi);
                    check(n%step==0,w.id+" "+name+" must be a multiple of "+std::to_string(step));
                    return n;
                };
                f.x=aligned("bank_x",-5000,5000,2);
                f.z=aligned("bank_z",-5000,5000,2);
                f.width=aligned("bank_width_m",8,128,4);
                f.top=aligned("bank_top_m",4,128,4);
                f.run=aligned("bank_run_m",2,128,2);
                f.height=float(w.number("bank_height_m",.01,100));
                check(std::abs(f.x)+f.width/2<f.extent && std::abs(f.z)+f.run+f.top/2<f.extent,
                      w.id+" bank must fit inside extent_m");
            }
        }
        // Validate against the live transfer rules without changing the active mission.
        if(mission.values.contains("casualty")) (void)flag(mission,"casualty");
        casualty=std::any_of(people.cast.begin(),people.cast.end(),[](const auto& a){return a.role==infantry::Role::casualty;});
        try { (void)Inventory(stock,casualty); }
        catch(const std::logic_error& e) { throw std::runtime_error(kit.id+": "+e.what()); }
        for(auto& [field,ref]:w.values) if(field.starts_with("prop.") && !ref.empty() &&
                (field.ends_with(".model") || field.ends_with(".character"))) {
            auto prefix=field.substr(0,field.rfind('.')+1);
            const Record* person=field.ends_with(".character") ? &c.link(w,field,"character") : nullptr;
            if(person && person->get("model").empty()) continue;
            auto& asset=person ? c.link(*person,"model","model") : c.link(w,field,"model");
            model::Instance instance;
            if(person) {
                check(w.get(prefix+"model").empty(),w.id+" duplicate preview model");
                auto& rig=c.link(*person,"rig","skeleton");
                auto& anim=c.link(*person,"motion","animation");
                auto& play=instance.motion;
                setting(anim,"speed",play.speed,0,8);
                setting(anim,"weight",play.weight,0,1);
                setting(w,prefix+"phase",play.phase,0,1);
                if(visuals) {
                    auto& a=*c.modelFor(asset.id).asset;
                    check(!a.skins.empty(),asset.id+" needs a skin");
                    auto find=[&](auto& rows,const std::string& name) {
                        for(model::Key j=0;j<rows.size();j++) if(rows[j].name==name) return j;
                        throw std::runtime_error(asset.id+" missing node or clip "+name);
                    };
                    for(auto& [role,name]:rig.values) if(role.starts_with("bone."))
                        play.roles.emplace_back(role.substr(5),find(a.nodes,name));
                    if(!anim.get("idle").empty()) play.clip=find(a.clips,anim.get("idle"));
                    if(!anim.get("overlay").empty()) play.overlay=find(a.clips,anim.get("overlay"));
                    if(!anim.get("mask").empty()) {
                        for(auto& [role,node]:play.roles) if(role==anim.get("mask")) play.mask=node;
                        check(play.mask!=model::none,anim.id+" missing skeleton role "+anim.get("mask"));
                    }
                }
            }
            instance.at={float(w.number(prefix+"x",-100000,100000)),float(w.number(prefix+"y",-10000,10000)),
                         float(w.number(prefix+"z",-100000,100000))};
            setting(w,prefix+"scale",instance.scale,.001,1000);
            setting(w,prefix+"yaw_rad",instance.yaw,-6.29,6.29);
            if(visuals) {
                instance.asset=c.modelFor(asset.id).asset;
                if(person && person->id==mission.get("character") && !paths.wearer.sections.empty()) {
                    // Preserve each preview transform and clip while sharing the live mesh.
                    auto motion=std::move(instance.motion);
                    auto at=instance.at;
                    auto scale=instance.scale,yaw=instance.yaw;
                    instance=paths.wearer;
                    instance.motion=std::move(motion);
                    instance.at=at; instance.yaw=yaw; instance.scale=scale;
                } else if(person) {
                    check(person->get("fit").empty(),person->id+" fitted preview requires matching mission character");
                    dress(*person,instance);
                }
                paths.models.push_back(std::move(instance));
            }
        }
        paths.seed=w.integer("seed",0,2147483647);
        if(visuals) paths.terrain=resource(c,w,"terrain");
        for(auto& [field,value]:w.values) if(field.starts_with("part.") && field.ends_with(".type")) {
            auto k=field.substr(0,field.size()-4);
            check(value=="box" && paths.blocks.size()<256,w.id+" unsupported world part");
            auto n=[&](const char* f,double low,double high){return float(w.number(k+f,low,high));};
            paths.blocks.push_back({n("x",-100000,100000),n("y",-10000,10000),n("z",-100000,100000),
                n("hx",.02,100)*2,n("hy",.02,100)*2,n("hz",.02,100)*2,unsigned(w.integer(k+"colour",0,0xffffff))});
        }
        if(key=="island") {
            paths.survey=resourcePath(c,w,"survey");
            setting(w,"water_absorption",paths.waterAbsorption,.05,10);
            setting(w,"water_reflection",paths.waterReflection,0,1);
            setting(w,"wet_darkening",paths.wetLook.x,0,1);
            setting(w,"water_roughness",paths.wetLook.y,.04,1);
            setting(w,"canopy_reflection",paths.wetLook.z,0,1);
            setting(w,"rut_detail_m",paths.rutDetail,0,16);
            setting(w,"stone_size",paths.stoneSize,.25,3);
            setting(w,"leaf_width",paths.leafWidth,.25,3);
            setting(w,"grass_sway",paths.grassSway,0,2);
            setting(w,"grain_strength",paths.grainStrength,0,2);
            setting(w,"foam",paths.foam,0,1);
            setting(w,"ripple_rate",paths.ripple,0,5);
            paths.waterMotion=waterMotion(w);
            if(mission.values.contains("water_motion")) paths.waterMotion=waterMotion(mission);
            setting(w,"wave_scale",paths.waveScale,0,2);
            setting(w,"wave_height_m",paths.waveHeight,0,.15);
            setting(w,"view_m",paths.landscapeRange,0,1000000);
            setting(w,"terrain_error_px",paths.landscapePixels,.5,32);
            setting(w,"visibility_m",paths.visibilityMetres,10,1000000);
            setting(w,"upper_haze",paths.upperHaze,0,1);
            setting(w,"fog_height_m",paths.fogHeight,1,10000);
            if(w.values.contains("terrain_cache_mib")) paths.landscapeBudget=w.integer("terrain_cache_mib",32,512);
            island::Plan plan(paths.survey);
            paths.regional=!plan.ground.habitats.empty();
            deformable=plan.forestry || plan.ground.side>0;
            paths.forestry=plan.forestry && !paths.regional;
            paths.surveyRevision=plan.revision;
            if(paths.forestry) paths.channel=float(w.number("channel_x",-450,450));
        }
        if(key=="track") {
            auto n=[&](const char* k,float lo,float hi){return float(w.number(k,lo,hi));};
            paths.track=std::make_shared<Track>(Track{n("road_half_m",1,10),n("bend_m",-15,15),
                n("rut_m",0,.4f),n("snow",0,1),n("relief_m",0,2),w.integer("extent_m",32,160),unsigned(paths.seed)});
            setting(w,"visibility_m",paths.visibilityMetres,10,1000000);
        }
        bool winter=key=="track" || (key=="island" && (paths.forestry || paths.regional)) || key=="finland";
        if(winter) {
            auto& forest=c.link(w,"forest","vegetation");
            constexpr const char* species[]={"spruce_tree","pine_tree","birch_tree","snag"};
            for(int i=0;i<4;++i) {
                auto& tree=c.link(forest,species[i],"tree");
                paths.radius[i]=float(tree.number("radius_m",.01,4));
                paths.heights[i]=float(tree.number("height_m",.1,100));
                paths.threshold[i]=float(tree.number("threshold",0,1));
                check(!i || paths.threshold[i]>=paths.threshold[i-1],forest.id+" unordered species thresholds");
            }
            check(paths.threshold[3]==1,forest.id+" incomplete tree distribution");
            setting(forest,"min_scale",paths.minScale,.1,4);
            setting(forest,"max_scale",paths.maxScale,.1,4);
            check(paths.minScale<=paths.maxScale,forest.id+" inverted size range");
            setting(forest,"young_scale",paths.youngScale,.1,1);
            if(forest.values.contains("young_every")) paths.youngEvery=forest.integer("young_every",1,10000);
            paths.broadleaf=broadleafAtStart(forest,paths.skyOnly?paths.skyOnly->clock.month:climate.clock.month);
            setting(forest,"canopy_m",paths.canopyRange,400,100000);
            setting(forest,"cluster_m",paths.canopyGroup,4,64);
            paths.density=float(forest.number("density",0,1));
            paths.scale=float(forest.number("scale",.25,3));
            if(paths.regional) {
                setting(forest,"clearance_m",paths.clearing,0,12);
                setting(forest,"ground_cover_m",paths.coverRange,32,256);
                setting(forest,"clutter_m",paths.detailRange,0,48);
                setting(forest,"recovery_hours",paths.recoveryHours,0,720);
                setting(forest,"gravel_depth_m",paths.reliefDepth.x,0,.06);
                setting(forest,"mud_depth_m",paths.reliefDepth.y,0,.06);
                setting(forest,"snow_depth_m",paths.reliefDepth.z,0,.06);
                setting(forest,"rocks_m",paths.rockRange,64,600);
                for(unsigned i=0;i<26;++i) {
                    auto field=std::string("habitat.")+char('a'+i);
                    if(!forest.values.contains(field)) continue;
                    auto& rec=c.link(forest,field,"habitat");
                    auto& h=paths.habitats[i];
                    setting(rec,"stocking",h.trees,0,2);
                    setting(rec,"size",h.scale,.1,2);
                    setting(rec,"grass",h.cover,0,4);
                    setting(rec,"rocks",h.rocks,0,8);
                    setting(rec,"wood",h.wood,0,4);
                    setting(rec,"channel_m",h.channel,0,.4);
                    setting(rec,"edge_growth",h.edgeGrowth,0,3);
                    setting(rec,"grove_m",h.groveMetres,4,512);
                    setting(rec,"openings",h.openings,0,1);
                    setting(rec,"infill",h.infill,0,1);
                    setting(rec,"secondary_scale",h.secondaryScale,.25,1.25);
                    paths.layered|=h.infill>0;
                    setting(rec,"shade",h.shade,0,1);
                    setting(rec,"micro_relief_m",h.microRelief,0,.15);
                    setting(rec,"clumps",h.clumps,0,4);
                    setting(rec,"tuft_scale",h.tuftScale,.25,1.75);
                    setting(rec,"relief_m",h.relief,0,.6);
                    h.exclusion=h.trees==0 && h.cover==0 && h.rocks==0 && h.wood==0;
                    setting(rec,"stone_scale",h.stones,.1,3);
                    setting(rec,"shrubs",h.shrubs,0,1);
                    setting(rec,"saplings",h.saplings,0,1);
                    setting(rec,"litter",h.litter,0,1);
                    setting(rec,"reeds",h.reeds,0,1);
                    setting(rec,"hummock_m",h.hummock,0,.6);
                    setting(rec,"spacing_m",h.spacing,3,30);
                    setting(rec,"cluster",h.cluster,0,1);
                    if(rec.values.contains("spruce")) {
                        float sum=0;
                        for(int k=0;k<4;++k) {
                            constexpr const char* names[]={"spruce","pine","birch","snag"};
                            sum+=float(rec.number(names[k],0,1));
                            h.mix[k]=sum;
                        }
                        check(std::abs(sum-1)<.0001f,rec.id+" species fractions must sum to one");
                    }
                }
            }
            if(visuals) paths.trees=resource(c,forest,"trees",true);
        }
        bool physical=mission.get("provider.deformation","disabled")=="physical";
        check(!physical || deformable,id+" physical deformation requires a soil contact area");
        deformable=physical;
        bool towing=mission.get("provider.towing","enabled")!="disabled";
        // A mission can select one public damage policy across the fleet.
        const auto policy=mission.get("provider.vehicle_damage");
        check(policy.empty() || policy=="disabled" || policy=="components" || policy=="threshold",
              id+" unknown vehicle damage provider");
        // The legacy single spawn and repeatable entries use the same compiler.
        std::map<std::string,int> placed;
        std::set<int> occupied;
        SimulationCompiler kernels(c,mission);
        simulation=kernels.plan;
        auto place=[&](std::string field,std::string prefix) {
            check(fleet.size()<64,w.id+" too many vehicles");
            auto& v=c.link(w,field,"vehicle");
            auto& art=fleet.empty()?paths:paths.fleet.emplace_back();
            auto spec=std::make_shared<VehicleSpec>(vehicle(v,v.get("entry")=="walk",&art,&mission));
            kernels.vehicle(*spec,v.id,field=="vehicle"?"primary":field.substr(8,field.size()-19));
            if(spec->wing) if(auto law=spec->curve(sim::lift))
                check(law->y[0]==0,v.id+" fixed-wing lift response must be zero at zero incidence");
            check((!spec->aircraft && !spec->thrustN) || (!campaignSlots && mission.get("network_slots").empty()),
                  id+" aircraft currently require local, non-campaign missions");
            if(!policy.empty()) spec->damage.mode=policy=="disabled" ? DamageMode::disabled :
                policy=="threshold" ? DamageMode::threshold : DamageMode::components;
            float lift=v.values.contains("spawn_height_m") ? float(v.number("spawn_height_m",0,10)) :
                       (spec->walkable?1.033f:.89f);
            setting(v,"turret_x",art.turret.x,-10,10);
            setting(v,"turret_y",art.turret.y,-10,10);
            setting(v,"turret_z",art.turret.z,-20,20);
            art.walkable=spec->walkable;
            art.vehicle=!visuals || v.get("model").empty()?"":modelPath(c,v,&art.vehicleAsset);
            float angle=0;
            setting(w,prefix+"yaw",angle,-6.29f,6.29f);
            if(!towing) {spec->hitch.reset();spec->drawbar.reset();spec->service.points.clear();}
            auto parent=towing?w.get(prefix+"tow"):"";
            int tow=-1;
            if(!parent.empty()) {
                check(placed.contains(parent),w.id+" tow must reference a preceding vehicle placement");
                tow=placed.at(parent);
                check(spec->drawbar && fleet[tow].config->hitch && occupied.insert(tow).second,
                      w.id+" requires a drawbar and free hitch");
            }
            check(placed.emplace(field=="vehicle" ? "primary" : field.substr(8,field.size()-19),int(fleet.size())).second,
                  w.id+" duplicate vehicle placement");
            fleet.push_back({spec,float(w.number(prefix+"x",-100000,100000)),
                float(w.number(prefix+"z",-100000,100000)),lift,angle,tow});
        };
        if(!w.get("vehicle").empty()) place("vehicle","vehicle_");
        for(auto& [field,value]:w.values)
            if(field.starts_with("vehicle.") && field.ends_with(".definition"))
                place(field,field.substr(0,field.size()-10));
        kernels.finish(people.cast,paths.perception.decisions.enabled());
        hasVehicle=!fleet.empty();
        if(hasVehicle) {
            chassis=*fleet.front().config;
        }
        if(mission.values.contains("response.enabled") && flag(mission,"response.enabled")){
            check(paths.perception.navigation.enabled() && actors && !replacements && !campaignSlots && mission.get("network_slots").empty() &&
                hasVehicle && chassis.aircraft && chassis.aircraft->interior && chassis.aircraft->interior->navigation,
                id+" response needs navigation, a local crew, primary aircraft and working map");
            auto plan=std::make_shared<ResponsePlan>();
            auto& a=*plan;
            auto point=[&](const char* key){
                Vec v{};std::istringstream in(mission.require(key));std::string extra;
                check((in>>v.x>>v.z) && !(in>>extra) && std::isfinite(v.x) && std::isfinite(v.z),id+" invalid "+key);
                return v;
            };
            a.base=point("response.base");a.hospital=point("response.hospital");
            a.padRadius=float(mission.number("response.pad_m",2,50));
            a.fuelRate=float(mission.number("response.fuel_lps",0,100));
            a.chargeRate=float(mission.number("response.charge_aps",0,50));
            a.reach=float(mission.number("response.reach_m",.9,2));
            a.spacing=float(mission.number("response.escort_m",1,5));
            a.wait=float(mission.number("response.wait_m",2,10));
            check(a.wait>a.spacing && a.spacing>=a.reach,id+" invalid escort spacing");
            a.seed=mission.integer("response.seed",0,2147483647);
            auto duration=[&](const char* key){return int(std::round(mission.number(key,.1,3600)*100));};
            a.settle=duration("response.settle_s");a.unload=duration("response.unload_s");
            a.interval=duration("response.interval_s");
            auto role=[&](const char* key){
                unsigned who=mission.integer(key,1,2147483647);
                check(std::any_of(people.cast.begin(),people.cast.end(),[&](auto& row){
                    return row.id==who && row.subject==Subject::friendly && row.role==infantry::Role::guard;
                }),id+" expected friendly guard for "+key);
                return who;
            };
            a.medic=role("response.medic");a.patient=role("response.patient");
            a.medicSeat=mission.integer("response.medic_seat",1,chassis.capacity-1);
            a.patientSeat=mission.integer("response.patient_seat",1,chassis.capacity-1);
            auto& access=chassis.aircraft->interior->access;
            check(a.medic!=a.patient && a.medicSeat!=a.patientSeat && access[a.medicSeat]==access[a.patientSeat] &&
                  infantry::length(chassis.seats[a.medicSeat]-chassis.seats[a.patientSeat])<=2,
                  id+" response requires two distinct people and adjacent seats sharing a door");
            for(auto& [key,value]:mission.values)if(key.starts_with("response.site.") && !value.empty()){
                ResponsePlan::Site site;std::istringstream in(value);
                check((in>>site.point.x>>site.point.z>>site.injury>>site.bleed>>site.wetWeight>>site.nightWeight) &&
                    std::getline(in>>std::ws,site.label) && !site.label.empty() && site.label.size()<=19 &&
                    site.label.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -")==std::string::npos &&
                    site.injury>0 && site.injury<=.5f && site.bleed>0 && site.bleed<=.001f &&
                    site.wetWeight>0 && site.wetWeight<=100 && site.nightWeight>0 && site.nightWeight<=100 &&
                    a.sites.size()<128,id+" invalid "+key);
                a.sites.push_back(site);
            }
            check(!a.sites.empty(),id+" response requires a landing site");
            response=plan;
        }
    }
    // Authoritative launches only. Packaged missions and inherited mod
    // presets take this same path. Solo and network rosters may differ.
    CampaignProfile selectCampaign(World& w,std::string slot,bool network) const {
        auto p=campaign;
        if(slot.empty()) return p;
        check(campaignSlots && identifier(slot) && slot.size()<=32,id+" invalid or disabled campaign slot");
        check(!p.offlineEnvironment || w.soilArea.climate,id+" campaign_offline_environment requires a calendar");
        p.slot=(network?"host-":"solo-")+slot;
        p.lock="M08.4/"+id+"/"+world+"/"+std::to_string(paths.surveyRevision)+(network?"/host":"/solo");
        for(auto& package:lock->order)
            p.lock+="/"+package.id+"@"+package.version+"#"+std::to_string(package.content);
        if(simulation)p.lock+="/simulation1-"+std::to_string(simulation->fingerprint);
        if(script) {
            auto program=std::make_shared<MissionProgram>(*script);
            program->campaign=true;
            w.script=program;
            std::uint64_t hash=14695981039346656037ull;
            auto mix=[&](const std::string& text){
                for(unsigned char b:text) if(b!='\r') hash=(hash^b)*1099511628211ull;
                hash*=1099511628211ull;
            };
            mix(script->source);
            for(auto& [key,source]:script->modules) {mix(key);mix(source);}
            p.lock+="/js-"+std::to_string(hash);
        }
        return p;
    }
    // Both launch paths bind gameplay placement after terrain exists.
    void prepare(Scene& scene,bool publishNavigation=false) const {
        auto& w=scene.world;
        w.soilArea.deformable=deformable;
        BindingScope scope(w.definitions());
        auto position=[&](float px,float pz,float lift) {
            check(w.terrain.contains(px,pz,.001f),id+" spawn outside terrain");
            float y=w.terrain.ground(px,pz);
            if(w.soilArea.contains(px,pz)) {
                Soil soil; soil.area=w.soilArea; y=soil.ground(px,pz);
            }
            if(!paths.obstacles.empty() && paths.obstacles.front().anchored)
                y=std::max(y,w.support({px,y,pz},y+1.f));
            return Vec{px,y+lift,pz};
        };
        w.response=response;
        if(response){
            auto verify=[&](Vec p,float margin){
                check(w.terrain.contains(p.x,p.z,margin),id+" response location outside terrain");
            };
            verify(response->base,response->padRadius);
            verify(response->hospital,response->padRadius);
            for(auto& site:response->sites) verify(site.point,1.f);
        }
        w.breeze=paths.wind;
        w.vehicles=hasVehicle;
        w.control=control;
        auto extra=std::make_shared<std::vector<Truck>>();
        for(size_t i=0;i<fleet.size();++i) {
            auto& spawn=fleet[i];
            auto mode=spawn.config->walkable ? VehicleType::walk : VehicleType::direct;
            Truck v(mode,position(spawn.x,spawn.z,spawn.lift),spawn.config,spawn.yaw);
            v.host=Truck::id+int(i);
            v.tow=spawn.tow;
            if(v.tow>=0) {
                auto& parent=v.tow ? extra->at(v.tow-1) : w.initialVehicle;
                check(infantry::length(parent.body.pose.point(*parent.spec().hitch)-v.body.pose.point(*v.spec().drawbar))<=.15f,
                      "Vehicle coupling anchors more than 15 cm apart");
            }
            v.emergencyAllowed=control.emergency;
            if(i) extra->push_back(v);
            else w.initialVehicle=v;
        }
        w.spawns=extra;
        w.replacements=replacements;
        if(replacements)for(auto& row:replacements->spawns)for(auto v:row)
            check(w.terrain.contains(v.x,v.z,.4f),id+" spawn outside map");
        w.start=position(x,z,0); w.heading=heading; w.rangeActors=actors; w.casualty=casualty;
        if(climate.clock.year) {
            auto layout=std::make_shared<WeatherLayout>();
            static_cast<Climate&>(*layout)=climate;
            float datum=w.terrain.streamed ? island::activeMap().roadLevel : 0;
            layout->build(w.soilArea.map ? w.soilArea.map->half : w.terrain.limit,w.terrain.originX,w.terrain.originZ,
                [&](float x,float z){return datum+w.terrain.ground(x,z);},
                [&](float x,float z){
                    auto i=int(w.soilArea.material(x,z));
                    return std::pair{climate.canopy[i],climate.permeability[i]};
                });
            w.soilArea.climate=layout;
        }
        if(paths.perception.navigation.enabled()){
            // Package order, mission, compiler version and survey identify
            // disposable data outside the immutable package tree.
            std::uint64_t key=paths.surveyRevision;
            if(lock)for(auto& e:lock->order)key=(key^e.content)*1099511628211ULL;
            auto folder=fs::path("build/navigation/v2")/std::to_string(key)/id;
            w.navigation=nav::prepareAtlas(w,paths.perception.navigation,folder,publishNavigation);
        }
        w.daylight={hour,rate,azimuth}; w.timeline=timeline; w.script=script;
    }
    Snapshot resolve(float range=0,const SessionAssets* presentation=nullptr) const {
        auto next=std::make_shared<Bindings>();
        auto files=std::make_shared<SessionAssets>(presentation?*presentation:paths);
        files->volume.prepare();
        if(range>0) files->landscapeRange=range;
        next->packages=lock;
        next->simulation=simulation;
        next->assets=files;
        next->person=std::make_shared<infantry::Human>(people.human);
        auto care=std::make_shared<Treatments>();
        care->values=people.procedures;
        next->care=care;
        next->ground=std::make_shared<Materials>(Materials{soils});
        if(hasVehicle) next->chassis=std::make_shared<VehicleSpec>(chassis);
        auto defaults=std::make_shared<EquipmentDefaults>();
        for(size_t i=0;i<defaults->items.size();++i) if(stock->defaults[i]>=0)
            defaults->items[i]=stock->definitions->at(stock->defaults[i]).data;
        next->stock=stock;
        next->equipment=defaults;
        if(layout==Scene::Layout::island) {
            BindingScope candidate(next);
            if(paths.forestry) next->sector=std::make_shared<koivu::Sector>();
            auto survey=std::make_shared<island::Meridia>();
            check(!paths.surveyRevision || survey->plan.revision==paths.surveyRevision,id+" map changed during load");
            next->survey=survey;
        }
        return next;
    }
    // Single-scene harnesses retain the explicit install entry point.
    void install() const {installed=resolve();}

};
// Play keeps only strings and lock references until a mission is launched.
struct Listing {
    std::string id,name,world;
    float hour;
    bool campaignSlots,script;
    std::shared_ptr<const PackageLock> lock;
    Fields systems;
    std::string vehicle;
};
struct Library {
    std::map<std::string,Listing> listings;
    Fields previews;
    std::vector<std::string> issues;
    Catalog catalog;
    std::map<std::string,Mission> missions;
    std::map<std::string,std::shared_ptr<const Mission>> backgrounds;
    std::map<std::string,Assembly> assemblies;
    // Bench-only assemblies exercise damage before a mobility provider exists.
    std::map<std::string,std::shared_ptr<const VehicleSpec>> benches;
    std::string diagnostic(std::string name) const {
        if(name.find('.')!=name.npos && missions.contains(name)) return name;
        if(name.empty()) name="default";
        std::string selected;
        for(auto& [ns,p]:catalog.packages) {
            auto it=p.authoring.find(name);
            auto candidate=it==p.authoring.end()?ns+"."+name:it->second;
            if(!missions.contains(candidate)) continue;
            check(selected.empty(),"Ambiguous mission shortcut "+name+" (use qualified ID)");
            selected=candidate;
        }
        check(!selected.empty(),"Missing mission shortcut "+name);
        return selected;
    }
    explicit Library(const fs::path& primary="assets/package.json",const fs::path& extra={},bool visuals=true,
                     const std::set<std::string>& disabled={},const std::string& online={},bool browse=false) {
        auto mount=[&](const fs::path& file,const std::set<std::string>& skip={}) {
            try {return catalog.load(file,skip);}
            catch(const std::exception& e) {
                if(!browse) throw;
                issues.push_back(file.string()+" "+e.what());
                return std::string{};
            }
        };
        std::set<std::string> bundled;
        if(fs::is_regular_file(primary)) {
            catalog.load(primary);
            for(auto& file:manifests(primary.parent_path()/"Packages"))
                bundled.insert(mount(file));
        }
        else check(!extra.empty(),"Missing base package and no active content folder");
        if(!extra.empty()) for(auto& file:manifests(extra)) {
            if(disabled.contains(file.lexically_relative(extra).generic_string())) continue;
            if(!mount(file,bundled).empty() && file.filename()=="package.json" && file.parent_path()!=extra)
                for(auto& child:manifests(file.parent_path()/"Packages")) mount(child,bundled);
        }
        if(!extra.empty() && extra.filename()=="Mods") {
            auto root=extra.parent_path()/"Missions";
            for(auto& file:manifests(root)) {
                auto key="Missions/"+file.lexically_relative(root).generic_string();
                if(!disabled.contains(key)) mount(file,bundled);
            }
        }
        catalog.compile(browse?&issues:nullptr);
        if(!browse) {compile(visuals,online,{});return;}
        for(auto& [ns,p]:catalog.packages) for(auto& [dep,version]:p.recommends) {
            auto candidate=catalog.packages.find(dep);
            try {
                if(candidate==catalog.packages.end() || !matchesVersion(candidate->second.version,version))
                    issues.push_back(ns+" recommends "+dep+" "+version+" (optional)");
            } catch(const std::exception& e) {issues.push_back(ns+" "+e.what());}
        }
        for(auto& [id,r]:catalog.records) if(r.get("kind")=="mission" && catalog.locks.contains(Catalog::owner(id))) {
            if(r.get("preset_only")=="true" && r.source("preset_only")==id) continue;
            try {
                auto config=selectProviders(catalog,r);
                catalog.plan(config);
                if(r.get("background")=="true") {
                    if(visuals) previews.emplace(id,r.require("name"));
                } else list(config);
            } catch(const std::exception& e) {issues.push_back(id+" "+e.what());}
        }
    }
    Library(const Catalog& index,const std::string& id,bool visuals,bool network)
        : catalog(index.active(id)) {
        if(network) networkProfile=index.profileHash();
        compile(visuals,network?id:"",id);
    }
    // Preserve strict LAN matching without retaining the discovery index.
    std::optional<unsigned> networkProfile;
    void list(const Record& r) {
        auto& w=catalog.link(r,"world","world");
        auto& person=catalog.link(r,"character","character");
        auto sky=weatherProvider(catalog,r);
        Listing entry{r.id,r.require("name"),w.id,float(r.number("hour",0,24)),
                      r.get("campaign_slots")=="true",!r.get("script").empty(),catalog.plans.at(r.id).lock,{},{}};
        std::string field="vehicle";
        if(w.get(field).empty()) for(auto& [key,value]:w.values)
            if(key.starts_with("vehicle.") && key.ends_with(".definition")) {field=key;break;}
        if(!w.get(field).empty()) {
            auto& v=catalog.link(w,field,"vehicle");
            auto wheels=std::count_if(v.values.begin(),v.values.end(),[](auto& part){
                return part.first.ends_with(".type") && part.second=="wheel";
            });
            entry.vehicle=v.get("motion")=="rotorcraft"?"Rotorcraft":std::to_string(wheels)+
                (v.get("entry")=="walk"?" wheels    /    Walkable cabin":" wheels    /    Direct entry");
        }
        auto& systems=entry.systems;
        systems["Weather"]=r.get("provider.weather",sky.id);
        systems["Deformable ground"]=r.get("provider.deformation","disabled");
        systems["Medical"]=r.get("provider.medical",person.require("medicine"));
        systems["Ground materials"]=r.get("provider.surfaces",w.require("surfaces"));
        systems["Volumetrics"]=r.get("provider.volumetrics",sky.get("volumetrics","disabled"));
        for(auto& cap:capabilities) if(!systems.contains(cap.label)) {
            auto value=r.get("provider."+std::string(cap.key),r.get(cap.field));
            if(value.empty()) value=std::string_view(cap.key)=="vehicle_damage"?"Per vehicle":
                std::string_view(cap.key)=="towing"?"Per vehicle":"disabled";
            systems[cap.label]=value;
        }
        if(entry.vehicle.empty()) systems["Vehicle damage"]=systems["Towing"]="disabled";
        for(auto& [field,value]:r.values) if(field.starts_with("simulation.")){
            simulationStage(catalog,r,field);
            systems["Simulation / "+field.substr(11)]=value;
        }
        listings.emplace(r.id,std::move(entry));
    }
    void compile(bool visuals,const std::string& online,const std::string& selected) {
        // Full validation still visits unused recipes. Play materialises art on first use.
        if(selected.empty()) for(auto& [id,r]:catalog.records)
            if(r.get("kind")=="model") catalog.prepareModel(r,visuals);
        for(auto& [ns,p]:catalog.packages) for(auto& [name,target]:p.authoring) {
            catalog.reference(ns,target);
            check(catalog.records.contains(target),ns+" invalid authoring target "+name);
        }
        bind::Profile{}.load(catalog);
        InventoryCompiler equipment(catalog,visuals);
        for(auto& [id,r]:catalog.records) {
            auto kind=r.get("kind");
            if(kind=="mission") {
                if(!selected.empty() && selected!=id) continue;
                if(r.get("preset_only")=="true" && r.source("preset_only")==id) continue;
                auto config=selectProviders(catalog,r);
                catalog.plan(config);
                const auto& lock=catalog.plans.at(id).lock;
                if(r.values.contains("background") && flag(r,"background")) {
                    if(visuals) {
                        auto m=std::make_shared<Mission>(catalog,config,equipment,visuals);
                        check(!m->campaignSlots && r.get("network_slots").empty() && m->script,
                              id+" background requires a script and forbids network slots and saves");
                        m->lock=lock;
                        backgrounds.emplace(id,std::move(m));
                    }
                    continue;
                }
                list(config);
                if(id==online && !r.get("network_roster").empty()) {
                    config.values["roster"]=r.require("network_roster");
                    config.origins["roster"]=r.source("network_roster");
                    config.values["actors"]="true";
                }
                missions.try_emplace(id,catalog,config,equipment,visuals).first->second.lock=lock;
            }
            else if(!selected.empty()) continue; // Standalone validation and benches belong to the full check.
            else if(kind=="assembly") {
                auto& graph=assemblies.emplace(id,Assembly::compile(r)).first->second;
                auto bench=std::make_shared<VehicleSpec>();
                bench->count=bench->capacity=bench->modules=0;
                bench->shell.clear();
                if(r.values.contains("mass_kg")) bench->dryKg=float(r.number("mass_kg",1,1e6));
                compileDamage(r,graph,*bench,true);
                serviceProfile(r,*bench);
                benches.emplace(id,std::move(bench));
            }
            else if(kind=="volume_profile") (void)compileVolume(r);
            else if(kind=="vehicle") vehicle(r,r.get("entry")=="walk");
            else if(kind=="navigation") (void)ai::compileMobility(r);
            else if(kind=="decisions") (void)ai::compileBehaviour(r);
            else if(kind=="perception") (void)ai::compilePolicy(catalog,r);
            else if(kind=="sense") (void)r.require("stage");
            else if(kind=="structure") (void)structure(r);
            else check(kind=="model" || kind=="menu_scene" || kind=="scene_burst" || kind=="object" || kind=="tree" || kind=="environment" || kind=="weather_front" || kind=="surfaces" ||
                       kind=="smoke_profile" || kind=="sensor_response" || kind=="combustion_profile" ||
                       kind=="flame_profile" || kind=="heat_profile" || kind=="spread_profile" ||
                       kind=="air_source" || kind=="impact_material" || kind=="emitter" || kind=="flare_launch" || kind=="effects" || kind=="audio" || kind=="interface" || kind=="character" || kind=="skeleton" || kind=="roster" || kind=="faction" ||
                       kind=="controls" || kind=="medical" || kind=="animation" || kind=="resource" || kind=="item" || kind=="ammunition" || kind=="world" ||
                       kind=="simulation_provider" || kind=="loadout" || kind=="vegetation" || kind=="habitat",id+" unknown kind "+kind);
        }
        check(!missions.empty() || backgrounds.contains(selected),"No playable missions "+selected);
    }
};
}
