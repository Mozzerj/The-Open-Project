// The package compiler and diagnostic scenes share this placement reader.
// Catalogue fields preserve preset overrides. Scene uses the same rows for collision and drawing.
#pragma once
#include "../content/catalog.hpp"
#include <sstream>

namespace top::range {
struct PlacementBox {
    float x{},y{},z{},w{},h{},d{};
    unsigned colour{};
    bool solid{},container{},collisionOnly{};
    int material{},surface{};
    float originX{},originZ{};
    bool anchored{};
};
using Structure=std::vector<PlacementBox>;

inline Structure structure(const content::Record& record) {
    Structure result;
    for(auto& [key,value]:record.values) if(key.starts_with("place.") && !value.empty()) {
        std::istringstream line(value);
        std::string kind,token;
        line>>kind;
        auto number=[&](double low,double high) {
            content::check(bool(line>>token),record.id+" incomplete "+key);
            return content::numeric(token,record.id+"."+key,low,high);
        };
        auto integer=[&](int high) {
            auto v=number(0,high);
            content::check(v==int(v),record.id+" expected integer in "+key);
            return int(v);
        };
        PlacementBox b;
        b.x=float(number(-500,500));
        b.y=float(number(-100,500));
        b.z=float(number(-500,500));
        if(record.values.contains("origin_x") || record.values.contains("origin_z")){
            b.anchored=true;
            b.originX=float(record.number("origin_x",-100000,100000));
            b.originZ=float(record.number("origin_z",-100000,100000));
        }
        b.container=kind=="container";
        if(!b.container) {
            b.collisionOnly=kind=="collider";
            content::check(kind=="box" || b.collisionOnly,record.id+" unknown shape in "+key);
            b.w=float(number(.001,500));
            b.h=float(number(.001,500));
            b.d=float(number(.001,500));
        }
        b.colour=integer(0xffffff);
        if(!b.container) {
            b.solid=integer(1)!=0;
            b.material=integer(39);
            b.surface=integer(4);
        }
        content::check(!(line>>token),record.id+" extra field in "+key);
        result.push_back(b);
    }
    return result;
}

// Standalone geometry probes build Scene without installing a mission.
// They deliberately read the same authored shapes as the packaged player.
inline const Structure& diagnosticStructure(const std::string& key) {
    static const auto fixtures=[] {
        content::Catalog c;
        auto root=c.load("assets/package.json");
        for(auto& file:content::manifests("assets/Packages")) c.load(file);
        c.compile();
        std::map<std::string,Structure> result;
        for(auto& [alias,id]:c.packages.at(root).authoring)
            if(c.records.at(id).get("kind")=="structure") result.emplace(alias,structure(c.records.at(id)));
        return result;
    }();
    return fixtures.at(key);
}
}
