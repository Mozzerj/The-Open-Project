// Play builds this tree once per catalogue refresh. The existing mission
// presets supply the names, systems and package locks used at launch.
// A leaf identifies one concrete mission, never a guessed mode/map pairing.
#pragma once
#include "../../range/content.hpp"

namespace top::range::shell {
struct PlayChoice {
    std::string name,mission;
    std::vector<std::string> details;
    std::vector<PlayChoice> options;
};

class MissionBrowser {
    using Group=std::vector<const data::Listing*>;
    std::vector<int> path;

    // A parent shows the common settings and flags any differences. A package
    // shared by several dependencies counts at most once per mission.
    static void describe(PlayChoice& item,const Group& group) {
        auto& lines=item.details;
        std::map<std::string,size_t> packages;
        auto systems=group.front()->systems;
        for(const auto* m:group) {
            for(auto& [key,value]:systems) if(m->systems.at(key)!=value) value="Varies by mission";
            for(const auto& p:m->lock->order) ++packages[p.id+" v"+p.version];
        }
        lines.push_back("SYSTEMS");
        for(auto& [key,value]:systems)
            lines.push_back(key+"    /    "+(value=="disabled"?"Off":value));
        lines.push_back("PACKAGES");
        for(auto& [name,count]:packages)
            lines.push_back(name+(count==group.size()?"":"  (some missions)"));
    }

public:
    std::vector<PlayChoice> modes;
    void build(const data::Library& lib) {
        reset();
        modes.clear();
        std::map<std::string,std::map<std::string,Group>> groups;
        for(const auto& [id,m]:lib.listings) {
            const auto& mission=lib.catalog.lookup(id,"mission");
            const auto& world=lib.catalog.lookup(m.world,"world");
            auto mode=mission.get("mode_name"),map=world.get("map_name");
            groups[mode.empty()?"Other":mode][map.empty()?m.world:map].push_back(&m);
        }
        for(auto& [name,maps]:groups) {
            auto& mode=modes.emplace_back();
            mode.name=name;
            Group all;
            for(auto& [map,group]:maps) {
                all.insert(all.end(),group.begin(),group.end());
                auto& location=mode.options.emplace_back();
                location.name=map;
                if(group.size()>1) {
                    location.details={name,std::to_string(group.size())+" missions"};
                    describe(location,group);
                }
                for(auto* m:group) {
                    auto& leaf=group.size()==1 ? location : location.options.emplace_back();
                    if(group.size()>1) leaf.name=m->name;
                    leaf.mission=m->id;
                    leaf.details.push_back(group.size()==1 ? name : name+" / "+map);
                    if(group.size()==1) leaf.details.push_back(m->name);
                    leaf.details.push_back(m->id);
                    describe(leaf,{m});
                }
            }
            auto description=lib.catalog.lookup(all.front()->id,"mission").get("mode_description");
            if(!description.empty() && std::all_of(all.begin(),all.end(),[&](auto* m){
                return lib.catalog.lookup(m->id,"mission").get("mode_description")==description;
            })) mode.details.push_back(description);
            mode.details.push_back(std::to_string(maps.size())+(maps.size()==1?" map":" maps")+
                                   "    /    "+std::to_string(all.size())+(all.size()==1?" mission":" missions"));
            describe(mode,all);
        }
    }
    const std::vector<PlayChoice>& entries() const {
        auto* choices=&modes;
        for(int i:path) choices=&choices->at(i).options;
        return *choices;
    }
    size_t depth() const {return path.size();}
    void reset() {path.clear();}
    bool enter(int index) {
        const auto& rows=entries();
        if(index<0 || size_t(index)>=rows.size() || rows[index].options.empty()) return false;
        path.push_back(index);
        return true;
    }
    int back() {
        if(path.empty()) return -1;
        int index=path.back();
        path.pop_back();
        return index;
    }
};
}
