// Mission compilation resolves the same public data contracts for core and mod records.
// Catalogue links enforce dependency ownership. Extensions add distinct named inputs.
#pragma once
#include "../../content/catalog.hpp"

namespace top::content {
inline Record weatherProvider(const Catalog& c,const Record& mission) {
    const auto& base=c.link(mission,"environment","environment");
    auto choice=mission.get("provider.weather",base.id);
    bool disabled=choice=="disabled";
    Record result=disabled || !mission.values.contains("provider.weather")
        ? base : c.link(mission,"provider.weather","environment");
    for(auto& [key,value]:mission.values) {
        if(key.starts_with("provider.") && key!="provider.weather" && key!="provider.vehicle_damage" && key!="provider.perception" && key!="provider.decisions" && key!="provider.navigation")
            check(false,mission.id+" unsupported provider "+key);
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
        result.values.erase("calendar_year");
        result.values.erase("volumetrics");
        result.values["wind_x"]=result.values["wind_z"]=result.values["wetness"]="0";
    }
    return result;
}
}
