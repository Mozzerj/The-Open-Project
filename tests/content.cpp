// The regression runner checks package isolation and mod behaviour here.
// Temporary manifests exercise the real registry, inventory and fallback geometry.
#include "../src/range/content.hpp"
#include "../src/range/vehicle_view.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;
using namespace top::content;
namespace {
template<class Fn> void rejects(Fn run) {
    try {run();} catch(const std::exception&) {return;}
    throw std::runtime_error("Invalid package accepted");
}
struct Workspace {
    fs::path path=fs::temp_directory_path()/("top-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Workspace() {fs::create_directory(path);}
    ~Workspace() {std::error_code ec; fs::remove_all(path,ec);}
};
}
int main() {
    data::Library official;
    check(official.missions.size()==7,"Stock mission count");
    auto& grid=official.missions.at("core.grid");
    grid.install();
    for(size_t i=0;i<items.size();++i) {
        auto& a=items[i]; auto& b=fixtureItems[i];
        check(a.name==std::string(b.name) && a.grams==b.grams && a.volume==b.volume &&
              a.litres10==b.litres10 && a.fetchTicks==b.fetchTicks,"Stock item mismatch");
    }
    check(Rifle::reloadTime==150 && Rifle::removeAt==111 && Rifle::insertAt==39,"Stock weapon timing");
    auto& heli=official.assemblies.at("core.helicopter");
    Bench a(heli),b(heli);
    for(int i=0;i<60;++i) a.step(heli,.5,1);
    auto state=[&](std::string key){return a.states.at(heli.indices.at(key));};
    check(state("main").rpm==3500./16 && state("tank").litres<74 && state("engine").temperature>15 &&
          b.states.at(heli.indices.at("tank")).litres==74,"Power flow or state isolation");
    auto rec=official.catalog.records.at("core.helicopter");
    rec.values["part.gearbox.input"]="main";
    rejects([&]{ Assembly::compile(rec); });
    rec.values["part.gearbox.input"]="tank";
    rejects([&]{ Assembly::compile(rec); });
    rec.values["part.gearbox.input"]="missing";
    rejects([&]{ Assembly::compile(rec); });
    Workspace temp;
    // A total conversion may have a different namespace and no base manifest.
    auto folder=temp.path/"standalone"/"replacement";
    fs::create_directories(folder);
    fs::copy("assets",folder,fs::copy_options::recursive);
    std::ifstream input("assets/package.json");
    std::string text{std::istreambuf_iterator<char>(input),{}};
    for(size_t i=0;(i=text.find("\"core",i))!=text.npos;i+=5) text.replace(i,5,"\"north");
    std::ofstream(folder/"package.json")<<text;
    data::Library alternate(temp.path/"absent.json",folder.parent_path());
    check(!alternate.catalog.packages.contains("core"),"Base package was still loaded");
    auto& workshop=alternate.missions.at("north.sandbox");
    workshop.install();
    auto flat=std::make_unique<Scene>(workshop.layout,false);
    workshop.prepare(*flat);
    check(flat->world.vehicles && flat->world.initialVehicle.spec().count==6 &&
          flat->world.initial.size()==1 && !flat->world.rangeActors,"Standalone workshop");
    auto truckCopy=flat->world.initialVehicle;
    check(truckCopy.body.pose.o.x==2 && truckCopy.body.pose.o.z==19,"Package vehicle spawn");
    truckCopy.chargeAh=0;
    truckCopy.startEngine();
    check(!truckCopy.running,"Empty battery started engine");
    truckCopy.chargeAh=2;
    truckCopy.startEngine();
    check(truckCopy.running && truckCopy.chargeAh<2 && !flat->world.initialVehicle.running,"Starter isolation");
    auto& dusk=alternate.missions.at("north.dusk");
    dusk.install();
    Inventory mixed(true);
    int worn=mixed.first(Store::head),spare=mixed.count()-1;
    int guard=mixed.first({Store::head,RangeStock::host(1)});
    check(mixed.record(worn)->key=="north.helmet" && mixed.record(spare)->key=="north.light_helmet" &&
          mixed.definition(guard)==mixed.definition(spare) && mixed.grams(spare)==980 &&
          mixed.grams(worn)==1340 && mixed.kind(worn)==mixed.kind(guard),"Multiple definitions for one role");
    check(mixed.move({worn,Store::head,Store::crate},true)==Result::ok &&
          mixed.move({spare,Store::crate,Store::head},true)==Result::ok &&
          mixed.record(mixed.first(Store::head))->key=="north.light_helmet","Variant transfer");
    auto training=std::make_unique<Scene>(dusk.layout,false);
    dusk.prepare(*training);
    check(training->world.initial.size()==9 && training->world.initial[5].support==4 &&
          training->world.timeline && training->world.timeline->front().tick==0,"Object placement and timeline");
    fs::remove(folder/"terrain.rgb");
    rejects([&]{data::Library missing(folder/"package.json");});
    data::Library headless(folder/"package.json",{},false);
    check(headless.missions.at("north.grid").stock->entries.size()==25,"Headless package");
    grid.install();
    check(mixed.record(spare)->key=="north.light_helmet","Session lost its definitions");
    auto mods=temp.path/"Mods";
    fs::create_directories(mods/"north");
    auto mod=mods/"north/package.json";
    std::ofstream(mod)<<R"({
      "id":"north","version":"1","requires":{"core":"1"},
      "definitions":{
        "helmet":{"preset":"core.helmet","name":"Patrol helmet","grams":1250},
        "round":{"preset":"core.ball","speed_mps":530,"grams":14},
        "carbine":{"preset":"core.rifle","interval_ticks":15,"ball":"north.round"},
        "kit":{"preset":"core.kit","item.helmet":"north.helmet","item.rifle":"north.carbine"},
        "truck":{"preset":"core.carrier","model":"","part.engine.max_rpm":5100,"part.tank.litres":99,
                 "part.gearbox.ratio":9,"part.wheel0.z":2.37,"part.drive.brake_nm":9990,"part.upper.angle_rad":2,"part.seat0.x":0.39},
        "forest":{"preset":"core.spruce","density":0.32},
        "world":{"preset":"core.island_world","vehicle":"north.truck","forest":"north.forest","seed":15},
        "demo":{"preset":"core.island","loadout":"north.kit","world":"north.world","hour":7},
        "yard":{"preset":"core.grid_world","part.wall.type":"box","part.wall.x":10,"part.wall.y":2,
                "part.wall.z":20,"part.wall.hx":1,"part.wall.hy":2,"part.wall.hz":3,"part.wall.colour":675000},
        "practice":{"preset":"core.grid","world":"north.yard"}
      }})";
    data::Library loaded("assets/package.json",mods);
    auto& demo=loaded.missions.at("north.demo");
    demo.install();
    Truck truck(VehicleType::btr80,{});
    check(truck.fuel==99 && truck.spec().maxRpm==5100 && truck.spec().finalDrive==9 &&
          truck.spec().mounts[0].z==2.37f && truck.spec().brake==9990 && truck.spec().seats[0].x==.39f && truck.spec().hinges[0].angle==2 && resources.vehicle.empty(),"Vehicle");
    UtilityModel fallback(truck.type);
    std::vector<infantry::BodyVertex> output;
    fallback.append(output,truck,false);
    check(!output.empty() && !fallback.seat.empty() && !fallback.panels[0].empty(),"Missing fallback parts");
    check(demo.hour==7 && resources.seed==15 && resources.density==.32f,"World");
    check(items[int(Item::helmet)].grams==1250 && std::string(items[int(Item::helmet)].name)=="Patrol helmet" &&
          launchSpeed[1]==530 && cartridgeGrams[1]==14 && Rifle::interval==15,"Kit");
    loaded.missions.at("north.practice").install();
    auto yard=std::make_unique<Scene>(grid.layout,false);
    grid.install();
    auto normal=std::make_unique<Scene>(grid.layout,false);
    check(yard->world.solids.size()==normal->world.solids.size()+1,"World placement");
    // Install the very same content in either discovery root.
    auto base=temp.path/"Base";
    fs::create_directory(base);
    fs::copy_file(mod,base/"content.json");
    for(auto& root:{base,mods}) {
        auto start=std::chrono::steady_clock::now();
        data::Library library("assets/package.json",root);
        auto warm=std::chrono::steady_clock::now();
        for(int i=0;i<10000;++i) {
            auto& m=library.missions.at("north.demo");
            if(m.names!=demo.names || m.chassis.torque!=demo.chassis.torque || m.paths.seed!=demo.paths.seed)
                throw std::runtime_error("Source-dependent data");
        }
        using Ms=std::chrono::duration<double,std::milli>;
        std::cout<<root.filename()<<" load_ms="<<Ms(warm-start).count()
                 <<" cached_10000_checks_ms="<<Ms(std::chrono::steady_clock::now()-warm).count()<<'\n';
    }
    auto bad=mods/"bad.json";
    for(auto text:{
        R"({"id":"north","version":"1","definitions":{"a":{"kind":"assembly"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "kit":{"preset":"core.kit","stock.017":"rifle primary 000"},
             "demo":{"preset":"core.grid","loadout":"b.kit"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "kit":{"preset":"core.kit","stock.999":"helmet head player"},
             "demo":{"preset":"core.grid","loadout":"b.kit"}}})",
        R"({"id":"b","version":"1","requires":{"core":"2"},"definitions":{"a":{"kind":"assembly"}}})",
        R"({"id":"b","version":"1","definitions":{"a":{"preset":"b.a"}}})",
        R"({"id":"b","version":"1","definitions":{"a":{"preset":"core.helmet"}}})",
        R"({"id":"b","id":"other","version":"1","definitions":{}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{"a":{"preset":"core.grid","hour":30}}})"}) {
        std::ofstream(bad)<<text;
        rejects([&]{data::Library broken("assets/package.json",mods);});
    }
    data::Library filtered("assets/package.json",mods,true,{"bad.json"});
    check(filtered.missions.contains("north.demo"),"Disabled package was still loaded");
    std::cout<<"PASS packages, stock data, mod mission, assembly, isolation and validation\n";
}
