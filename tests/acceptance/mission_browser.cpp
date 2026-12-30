// Run in the checkout for mod inheritance or from a staged release with
// --staged for both playable modes. No Win32, GPU or interactive input needed.
#include "../../src/game/ui/mission_browser.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;
using namespace top::range::shell;
using top::content::check;
namespace fs=std::filesystem;

static int indexOf(const MissionBrowser& browser,std::string_view name) {
    const auto& rows=browser.entries();
    for(size_t i=0;i<rows.size();++i) if(rows[i].name==name) return int(i);
    throw std::runtime_error("Missing choice "+std::string(name));
}
static bool shows(const PlayChoice& row,std::string_view text) {
    return std::any_of(row.details.begin(),row.details.end(),[&](const auto& s){return s.find(text)!=s.npos;});
}
static void verify(const data::Library& lib,bool staged) {
    MissionBrowser b;
    b.build(lib);
    check(!b.enter(-1) && !b.enter(int(b.entries().size())) && b.back()==-1,"Invalid selection");
    std::set<std::string> seen;
    auto visit=[&](auto& self)->void {
        const auto& rows=b.entries();
        for(size_t i=0;i<rows.size();++i) {
            auto& r=rows[i];
            check(shows(r,"Weather") && shows(r,"Deformable ground") && shows(r,"Medical") &&
                  shows(r,"PACKAGES") && shows(r,"core v1"),"Missing details for "+r.name);
            if(b.enter(int(i))) {
                check(r.mission.empty() && b.depth()<=2,"Category launches a mission");
                self(self);
                check(b.back()==int(i) && &rows==&b.entries(),"Back lost selection");
            } else {
                check(b.depth()>0 && seen.insert(r.mission).second,"Missing map step or duplicated leaf");
                const auto& m=lib.missions.at(r.mission);
                for(const auto& package:m.lock->order)
                    check(shows(r,package.id+" v"+package.version),"Missing package");
            }
        }
    };
    visit(visit);
    check(seen.size()==lib.missions.size(),"Unreachable mission");
    check(b.enter(indexOf(b,"Mage Marines")) && b.entries().size()==2,"Missing combat maps");
    for(auto& [map,id]:{std::pair{"Arena","sandbox.deathmatch"},std::pair{"Freight Yard","sandbox.freight"}}) {
        auto& leaf=b.entries()[indexOf(b,map)];
        auto& m=lib.missions.at(id);
        check(leaf.mission==id && m.script && m.replacements && !m.deformable && m.actors &&
              !shows(leaf,"bothnia v") && !shows(leaf,"extra v"),"Wrong combat preset or package leakage");
    }
    b.build(lib);
    check(b.depth()==0,"Refresh retained path");
    if(staged) {
        auto sar=indexOf(b,"SAR");
        check(shows(b.entries()[sar],"Varies") && b.enter(sar) && b.entries().size()==2,"SAR map choices");
        for(auto& [map,id]:{std::pair{"Meridia","bothnia.flight"},std::pair{"Training Airfield","bothnia.training"}}) {
            auto& leaf=b.entries()[indexOf(b,map)];
            auto& m=lib.missions.at(id);
            check(leaf.mission==id && m.chassis.aircraft && m.response && m.response->sites.size()>=2 &&
                  m.deformable==(m.id=="bothnia.flight") && !shows(leaf,"sandbox v"),"Wrong rescue preset");
        }
    } else {
        check(b.enter(indexOf(b,"Solo")) && b.entries().size()==1 &&
              b.entries().front().mission=="extra.solo" && shows(b.entries().front(),"Weather    /    Off"),
              "Single-map mode skipped the map step or ignored provider");
        b.reset();
        check(b.enter(indexOf(b,"Sandbox")) && b.enter(indexOf(b,"Proving Ground")) &&
              b.entries()[indexOf(b,"Another")].mission=="extra.more","Map with multiple missions");
        auto& lock=lib.missions.at("extra.more").lock->order;
        check(lock.size()==3 && lock[0].id=="core" && lock[1].id=="sandbox" && lock[2].id=="extra",
              "Diamond dependency order");
    }
    std::cout<<b.modes.size()<<" modes, "<<seen.size()<<" playable missions\n";
}
int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--staged") {
        verify(data::Library("assets/package.json",{},false),true);
        return 0;
    }
    auto root=fs::temp_directory_path()/("play-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root),"Cannot create Play fixture");
    struct Cleanup {fs::path root; ~Cleanup(){std::error_code ec;fs::remove_all(root,ec);}} cleanup{root};
    fs::copy_file("assets/maps/sandbox/package.json",root/"sandbox.json");
    fs::copy_file("assets/maps/sandbox/deathmatch.js",root/"deathmatch.js");
    std::ofstream(root/"extra.json")<<R"({
      "id":"extra","version":"1","requires":{"core":"1","sandbox":"1"},
      "definitions":{
        "more":{"preset":"sandbox.test","name":"Another"},
        "solo":{"preset":"sandbox.test","name":"Solo test","mode_name":"Solo","provider.weather":"disabled"}
      }})";
    verify(data::Library("assets/package.json",root,false),false);
}
