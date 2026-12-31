// Run in the checkout for mod inheritance or from a staged release with
// --staged for the shipped modes. No Win32, GPU or interactive input needed.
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
        constexpr struct { const char* id; const char* package; size_t panels; } flights[]={
            {"flighttest.brakes","flightstudy v",5},
            {"flighttest.intact","flightstudy v",5},
            {"flighttest.loss","flightstudy v",5},
            {"flighttest.a10","a10study v",6},
            {"flighttest.c130","c130study v",5}
        };
        check(b.enter(indexOf(b,"Flight Test")) && b.entries().size()==1 &&
              b.enter(indexOf(b,"Fjell")) && b.entries().size()==std::size(flights),"Missing Fjell flight test choices");
        for(auto [id,package,panels]:flights) {
            const auto& m=lib.missions.at(id);
            const auto& test=b.entries()[indexOf(b,m.name)];
            check(test.mission==id && m.script && m.script->observer &&
                  m.script->modules.contains("route") && m.script->modules.contains("circuit") &&
                  m.script->modules.contains("approach") && m.script->modules.contains("profile") &&
                  m.chassis.wing && m.chassis.wing->surfaces.size()==panels &&
                  m.chassis.wing->legs.size()==3 && m.chassis.wing->taxiThrust<m.chassis.thrustN &&
                  m.chassis.count==3 && !m.campaignSlots &&
                  shows(test,"fjell v") && shows(test,package),"Invalid flight circuit "+m.name);
        }
        b.reset();
        auto sar=indexOf(b,"SAR");
        check(shows(b.entries()[sar],"Varies") && b.enter(sar) && b.entries().size()==2,"SAR map choices");
        for(auto& [map,id]:{std::pair{"Meridia","bothnia.flight"},std::pair{"Training Airfield","bothnia.training"}}) {
            auto& leaf=b.entries()[indexOf(b,map)];
            auto& m=lib.missions.at(id);
            check(leaf.mission==id && m.chassis.aircraft && m.response && m.response->sites.size()>=2 &&
                  !m.deformable && !shows(leaf,"sandbox v"),"Wrong rescue preset");
        }
    } else {
        check(b.enter(indexOf(b,"Solo")) && b.entries().size()==1 &&
              b.entries().front().mission=="extra.solo" && shows(b.entries().front(),"Weather    /    Off"),
              "Single-map mode skipped the map step or ignored provider");
        b.reset();
        check(b.enter(indexOf(b,"Sandbox")) && b.enter(indexOf(b,"Proving Ground")) &&
              b.entries()[indexOf(b,"Another")].mission=="extra.more","Map with multiple missions");
        auto& lock=lib.missions.at("extra.more").lock->order;
        check(lock.size()>=3 && lock[0].id=="core" && lock[1].id=="sandbox" && lock[2].id=="extra" &&
              std::count_if(lock.begin(),lock.end(),[](auto& e){return e.id=="core";})==1,
              "Diamond dependency order");
    }
    std::cout<<b.modes.size()<<" modes, "<<seen.size()<<" playable missions\n";
}
int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--staged") {
        auto start=std::chrono::steady_clock::now();
        data::Library index("assets/package.json",{},true,{},{},true);
        auto elapsed=[&]{return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
        std::cout<<"Discovery "<<elapsed()<<" ms, "<<index.listings.size()<<" missions, "<<index.catalog.models.size()<<" models\n";
        check(index.issues.empty() && index.missions.empty() && index.catalog.models.empty(),"Discovery performed activation or found errors");
        start=std::chrono::steady_clock::now();
        data::Library full("assets/package.json",{},true);
        std::cout<<"Full validation "<<elapsed()<<" ms, "<<full.catalog.models.size()<<" models\n";
        verify(full,true);
        check(full.missions.size()==index.listings.size() && index.previews.size()==full.backgrounds.size(),"Index parity");
        for(auto& [id,name]:index.previews) {
            data::Library background(index.catalog,id,true,false);
            check(background.backgrounds.size()==1 && background.missions.empty(),"Background isolation");
        }
        for(auto& [id,row]:index.listings) {
            start=std::chrono::steady_clock::now();
            data::Library active(index.catalog,id,true,false);
            auto& m=active.missions.at(id);
            check(active.catalog.packages.size()==row.lock->order.size() && active.missions.size()==1 &&
                  *m.lock==*row.lock && m.name==row.name && m.world==row.world && !m.deformable,"Session isolation");
            std::cout<<id<<" "<<elapsed()<<" ms, "<<active.catalog.models.size()<<" models\n";
        }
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
    std::ofstream(root/"clinic.json")<<R"({
      "id":"clinic","version":"2.1","requires":{"core":"^1"},"optional":{"absent":"*"},
      "recommends":{"extra":"1"},"definitions":{
        "care":{"preset":"core.trauma","blood_loss_scale":0.25},
        "surface":{"preset":"core.surfaces","concrete.grip":0.6}
      }})";
    std::ofstream(root/"helper.js")<<"export function amount(){return 17;}";
    std::ofstream(root/"trial.json")<<R"({
      "id":"trial","version":"1","requires":{"clinic":">=2.0","core":"1"},
      "conflicts":{"extra":"*"},"definitions":{
        "logic":{"kind":"resource","path":"helper.js"},
        "play":{"preset":"core.grid","provider.module.helper":"trial.logic","provider.medical":"clinic.care","provider.surfaces":"clinic.surface",
                "provider.weather":"disabled","provider.towing":"disabled","provider.deformation":"physical"},
        "bare":{"preset":"core.grid","provider.loadout":"disabled","provider.perception":"disabled",
                "provider.weather":"disabled","provider.script":"disabled","actors":false},
        "wrong":{"preset":"core.grid","provider.medical":"core.climate"}
      }})";
    std::ofstream(root/"broken.json")<<"{";
    std::ofstream(root/"missing.json")<<R"({"id":"missing","version":"1","requires":{"absent":"1"},"definitions":{"bad":{"preset":"core.grid"}}})";
    std::ofstream(root/"clash.json")<<R"({"id":"clash","version":"1","requires":{"trial":"1","extra":"1"},"definitions":{"bad":{"preset":"trial.play"}}})";
    data::Library index("assets/package.json",root,false,{},{},true);
    check(index.issues.size()==4 && !index.listings.contains("trial.wrong") && index.listings.contains("extra.solo"),"Error isolation");
    data::Library active(index.catalog,"trial.play",false,false);
    data::Library bare(index.catalog,"trial.bare",false,false);
    for(auto id:{"ammunition","arms","inventory","equipment","awareness"})
        check(!bare.catalog.packages.contains(id),std::string("Inactive supplier ")+id);
    auto& m=active.missions.at("trial.play");
    check(m.script && m.script->modules.at("helper").find("return 17")!=std::string::npos,"Script selection");
    data::Library server(index.catalog,"trial.play",false,true);
    check(server.networkProfile==index.catalog.profileHash() && *server.missions.at("trial.play").lock==*m.lock,
          "Strict network profile or supplier mismatch");
    check(m.people.human.bloodLoss==.25f && m.soils[0].grip==.6f && m.deformable &&
          m.chassis.service.points.empty() && !m.chassis.hitch && !m.chassis.drawbar && !active.catalog.packages.contains("extra"),"Provider activation");
    check(!top::content::matchesVersion("2","^1") && top::content::matchesVersion("1.10",">=1.2"),"Version ordering");
    Soil soil;
    soil.area.deformable=false;
    ContactPatch p{{},{0,0,1},1,1,10000,1,.1f};
    soil.submit(p);soil.press(p);soil.commit();
    check(soil.pending.empty() && soil.tiles.empty(),"Disabled ground allocated state");
}
