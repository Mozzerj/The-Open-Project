// Mission compilation resolves wearable models and appearance records here.
// Both renderers use the resulting section selectors with the same live pose.
// Catalog supplies dependency-checked models. Inventory remains authoritative.
#pragma once
#include "../content/catalog.hpp"
#include "session_assets.hpp"
#include "actors.hpp"
#include <sstream>

namespace top::range::data {
using namespace top::content;

// A garment may use a subset of the character rig, in any joint order.
// Resolve it once, so equipping it never requires a mesh upload or extra pose.
inline void importGarment(model::Asset& body,const model::Asset& garment,
                          model::Key material,const std::string& key) {
    check(body.skins.size()==1 && garment.skins.size()==1,key+" requires a single skin");
    auto& src=garment.skins.front();
    auto& dst=body.skins.front();
    std::vector<unsigned> remap;
    for(size_t i=0;i<src.joints.size();++i) {
        auto& joint=garment.nodes[src.joints[i]];
        auto it=std::find_if(dst.joints.begin(),dst.joints.end(),[&](auto id){return body.nodes[id].name==joint.name;});
        check(it!=dst.joints.end(),key+" unknown joint "+joint.name);
        auto index=unsigned(it-dst.joints.begin());
        for(unsigned n=0;n<16;n++)
            check(std::abs(dst.inverseBind[index][n]-src.inverseBind[i][n])<.0001f &&
                  std::abs(body.nodes[*it].world[n]-joint.world[n])<.0001f,key+" incompatible bind "+joint.name);
        remap.push_back(index);
    }
    auto m=garment.materials.at(material);
    for(auto& image:m.images) if(image!=model::none) {
        auto& bytes=garment.images.at(image);
        auto it=std::find(body.images.begin(),body.images.end(),bytes);
        image=model::Key(it-body.images.begin());
        if(it==body.images.end()) body.images.push_back(bytes);
    }
    auto target=model::Key(body.materials.size());
    body.materials.push_back(std::move(m));
    auto node=std::find_if(body.nodes.begin(),body.nodes.end(),[](auto& n){return n.skin==0;});
    check(node!=body.nodes.end(),key+" missing skin binding");
    for(size_t level=0;level<body.levels.size();++level) {
        if(body.levels[level].empty()) continue;
        size_t source=level;
        while(source && garment.levels[source].empty()) --source;
        for(auto& part:garment.levels[source]) if(part.material==material) {
            check(!part.influences.empty() && garment.nodes[part.node].skin==0,key+" requires skinned geometry");
            auto& copy=body.levels[level].emplace_back(part);
            copy.node=model::Key(node-body.nodes.begin());
            copy.material=target;
            for(auto& v:copy.influences) for(auto& j:v.joint) j=std::uint16_t(remap.at(j));
        }
    }
}

inline void assemble(const Catalog& c,const Record& person,const Record& mission,
                     SessionAssets& paths,const StockPlan& stock,bool visuals) {
    auto fit=person.get("fit");
    if(fit.empty()) return;
    auto& suit=paths.wearer;
    auto& defs=*stock.definitions;
    for(auto& def:defs) {
        auto& r=c.lookup(def.key,"item");
        if(r.get("worn_model").empty()) continue;
        c.link(r,"worn_model","model");
        auto slot=def.data.socket.slot;
        check((slot==Store::head || slot==Store::eyes || slot==Store::radio || wearable(slot) ||
              (slot>=Store::trousers && slot<=Store::facewear)) && !r.require("fit").empty() &&
              !r.require("worn_section").empty(),r.id+" invalid wearable");
    }
    if(!visuals) return;
    check(bool(suit.asset),person.id+" missing fitted model");
    auto& base=*suit.asset;
    auto material=[](const model::Asset& a,const std::string& name,const std::string& id) {
        model::Key result=model::none;
        for(model::Key i=0;i<a.materials.size();++i) if(a.materials[i].name==name) {
            check(result==model::none,id+" duplicate material "+name);
            result=i;
        }
        check(result!=model::none && std::any_of(a.levels[0].begin(),a.levels[0].end(),
              [&](auto& p){return p.material==result;}),id+" missing material "+name);
        return result;
    };
    suit.sections.resize(base.materials.size());
    std::map<std::string,unsigned> regions;
    for(auto& [key,value]:person.values) if(key.starts_with("region.")) {
        auto i=material(base,key.substr(7),person.id);
        auto bit=regions.try_emplace(value,unsigned(regions.size())).first->second;
        check(bit<32,person.id+" excessive coverage regions");
        suit.sections[i].region=1u<<bit;
    }
    // Appearance choices occupy the three indices after the equipment slots.
    constexpr unsigned first=unsigned(Store::facewear)+1;
    static_assert(first+3==model::Look{}.parts.size());
    for(auto& [key,value]:person.values) if(key.starts_with("style.")) {
        auto i=material(base,key.substr(6),person.id);
        unsigned group=value=="face"?0:value=="hair"?1:value=="beard"?2:3;
        check(group<3,person.id+" invalid style group "+value);
        auto& section=suit.sections[i];
        section.slot=first+group;
        section.part=i+1;
        suit.layers[i]=model::head;
    }
    // Fitted substitutes, e.g. the matching eye area through a mask.
    for(auto& [key,value]:person.values) if(key.starts_with("covered.")) {
        auto i=material(base,key.substr(8),person.id);
        auto source=material(base,value,person.id);
        check(i!=source && suit.sections[source].region && !suit.sections[source].substitute &&
              !suit.sections[i].region && !suit.sections[i].part,person.id+" invalid substitute "+value);
        suit.sections[i]=suit.sections[source];
        suit.sections[i].substitute=true;
        suit.layers[i]=suit.layers[source];
    }
    auto appearance=[&](std::string text) {
        model::Look look;
        std::istringstream fields(text);
        std::string name;
        for(unsigned i=0;i<3;++i) {
            check(bool(fields>>name),person.id+" expected face, hair and beard");
            if(i && name=="none") continue;
            auto m=material(base,name,person.id);
            check(suit.sections[m].slot==first+i,person.id+" invalid appearance "+name);
            look.parts[first+i]=m+1;
        }
        check(!(fields>>name),person.id+" unexpected appearance field");
        return look;
    };
    suit.defaults=appearance(person.require("appearance"));
    paths.identities.assign(stock.members->size()+2,suit.defaults);
    auto select=[&](int host,const std::string& key) {
        if(mission.values.contains(key)) paths.identities.at(-1-host)=appearance(mission.require(key));
    };
    select(Store::player,"look.player");
    for(size_t i=0;i<stock.members->size();++i)
        select(RangeStock::host(int(i)),"look."+std::to_string(stock.members->at(i).id));
    paths.apparel.resize(defs.size());
    // Include only the selected loadout's equipment, supplies and roles.
    // Unrelated mods must not add GPU sections to every compatible character.
    std::vector<bool> used(defs.size());
    auto include=[&](int i){if(i>=0) used.at(i)=true;};
    for(auto i:stock.defaults) include(i);
    for(auto i:stock.supplies) include(i);
    for(auto& entry:stock.entries) include(entry.definition);
    for(auto& actor:stock.soldier) for(auto& entry:actor) include(entry.definition);
    std::shared_ptr<model::Asset> expanded;
    std::map<std::pair<std::string,model::Key>,model::Key> installed;
    for(size_t i=0;i<defs.size();i++) {
        if(!used[i]) continue;
        auto& def=defs[i];
        auto& r=c.lookup(def.key,"item");
        if(r.get("worn_model").empty()) continue;
        check(r.get("fit")==fit,def.key+" incompatible with "+fit);
        auto& art=c.link(r,"worn_model","model");
        auto& src=*c.models.at(art.id).asset;
        auto k=material(src,r.require("worn_section"),def.key);
        if(&src!=&base) {
            if(!expanded) expanded=std::make_shared<model::Asset>(base);
            auto [it,fresh]=installed.try_emplace(std::make_pair(art.id,k),model::Key(expanded->materials.size()));
            if(fresh) {
                importGarment(*expanded,src,k,def.key);
                suit.sections.emplace_back();
                suit.layers.push_back(model::body);
            }
            k=it->second;
        }
        auto& part=suit.sections[k];
        auto slot=def.data.socket.slot;
        check(!part.part || part.slot==slot,def.key+" conflicting material slots");
        part.slot=slot;
        part.part=k+1;
        suit.layers[k]=(slot==Store::facewear || slot==Store::head || slot==Store::eyes) ?
            model::head : slot==Store::gloves ? model::hands : model::body;
        auto& worn=paths.apparel[i];
        worn.material=k;
        if(r.values.contains("preview_rgb")) worn.tint=unsigned(r.integer("preview_rgb",0,0xffffff));
        if(!r.get("under_hair").empty()) {
            auto m=material(base,r.require("under_hair"),def.key);
            check(suit.sections[m].slot==first+1,def.key+" unknown fitted hair");
            worn.underHair=m+1;
        }
        worn.part=k+1;
        std::istringstream names(r.get("covers"));
        for(std::string name;names>>name;) {
            check(regions.contains(name),def.key+" unknown coverage "+name);
            worn.covers|=1u<<regions.at(name);
        }
    }
    if(expanded) suit.asset=expanded;
    // Standing previews use the same initial issue as the live local character.
    suit.defaults=paths.identities.front();
    for(auto& item:stock.entries) if(item.destination.host==Store::player && loadout.accepts(item.destination.slot)) {
        auto& part=paths.apparel.at(item.definition);
        suit.defaults.parts[item.destination.slot]=part.part;
        suit.defaults.covered|=part.covers;
        if(part.underHair) suit.defaults.parts[first+1]=part.underHair;
    }
}
}
