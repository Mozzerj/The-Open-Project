// Mission compilation resolves the same public data contracts for core and mod records.
// Catalogue links enforce dependency ownership. Extensions add distinct named inputs.
#pragma once
#include "../../content/catalog.hpp"

namespace top::content {
// Every definition passes through these contracts before either preview or
// activation. References retain the package that declared the override.
struct Capability {
    const char* key;
    const char* label;
    const char* kind;
    const char* field;
    bool optional;
};
inline constexpr Capability capabilities[]{
    {"weather","Weather","environment","environment",true},
    {"deformation","Deformable ground","","",true},
    {"surfaces","Ground materials","surfaces","",false},
    {"medical","Medical","medical","",false},
    {"perception","AI perception","perception","",true},
    {"decisions","AI decisions","decisions","",true},
    {"navigation","AI navigation","navigation","",true},
    {"vehicle_damage","Vehicle damage","","",true},
    {"towing","Towing","","",true},
    {"volumetrics","Volumetrics","volume_profile","",true},
    {"effects","Effects","effects","effects",false},
    {"audio","Audio","audio","audio",false},
    {"character","Character","character","character",false},
    {"roster","Roster","roster","roster",false},
    {"loadout","Equipment","loadout","loadout",true},
    {"interface","Interface","interface","interface",false},
    {"script","Mission logic","resource","script",true}
};
inline Record selectProviders(const Catalog& c,const Record& source) {
    auto r=source;
    for(auto& [field,value]:source.values) if(field.starts_with("provider.")) {
        auto name=field.substr(9);
        auto set=[&](const std::string& target,const std::string& setting){
            r.values[target]=setting;
            r.origins[target]=source.source(field);
        };
        if(name.starts_with("module.") && name.size()>7) {
            c.link(source,field,"resource");
            set(name,value);
            continue;
        }
        auto it=std::find_if(std::begin(capabilities),std::end(capabilities),[&](auto& cap){return name==cap.key;});
        check(it!=std::end(capabilities),source.id+" unsupported provider "+field);
        if(value=="disabled") {
            check(it->optional,source.id+" requires "+name);
            if(name=="script" || name=="loadout") set(name,"");
        } else if(*it->kind) {
            c.link(source,field,it->kind);
            if(*it->field) set(it->field,value);
        } else {
            bool ok=name=="vehicle_damage" ? value=="components" || value=="threshold" :
                    name=="towing" ? value=="enabled" : value=="physical";
            check(ok,source.id+" invalid "+field+" "+value);
        }
    }
    if(r.get("provider.script")=="disabled") {
        std::erase_if(r.values,[](auto& field) {
            return field.first.starts_with("module.") || field.first.starts_with("provider.module.");
        });
    }
    return r;
}
inline Record weatherProvider(const Catalog& c,const Record& mission) {
    const auto& base=c.link(mission,"environment","environment");
    bool disabled=mission.get("provider.weather")=="disabled";
    Record result=base;
    for(auto& [key,value]:mission.values) {
        if(!key.starts_with("extend.")) continue;
        check(key.starts_with("extend.weather.") && key.size()>15,mission.id+" unsupported extension "+key);
        check(!disabled && result.values.contains("calendar_year"),mission.id+" "+key+" requires active seasonal weather");
        auto& extension=c.link(mission,key,"weather_front");
        auto prefix="front."+key.substr(15)+".";
        for(auto field:{"x","z","vx","vz","radius_m","mm_h","cooling_c","repeat_h","start_h"}) {
            check(result.values.emplace(prefix+field,extension.require(field)).second,
                  mission.id+" conflicting weather front "+prefix+field);
        }
    }
    if(disabled) {
        // The mission clock still drives the sun and moon. Suppress the
        // weather effects here and skip the water grid in the loader.
        result.values.erase("volumetrics");
        result.values.erase("snowflakes");
        result.values["wind_x"]=result.values["wind_z"]=result.values["wetness"]="0";
    }
    return result;
}
}
