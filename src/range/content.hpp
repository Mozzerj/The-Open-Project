#pragma once
#include "../content/assembly.hpp"
#include "scene.hpp"
#include "rifle.hpp"
#include "vehicle.hpp"

namespace top::range::data {
using namespace top::content;
inline std::string resource(const Catalog& c,const Record& r,const std::string& key,bool directory=false) {
    auto& asset=c.link(r,key,"resource");
    fs::path path=asset.require("path");
    check(!path.has_root_path() && path.string().find(':')==std::string::npos,asset.id+" invalid path");
    check(std::none_of(path.begin(),path.end(),[](const auto& part){return part=="..";}),asset.id+" invalid path");
    auto root=fs::canonical(fs::absolute(asset.directory.empty()?fs::path("."):asset.directory));
    auto target=fs::canonical(root/path);
    auto relative=target.lexically_relative(root);
    check(!relative.empty() && *relative.begin()!=".." &&
          (directory ? fs::is_directory(target) : fs::is_regular_file(target)),asset.id+" invalid resource");
    return target.string()+(directory?"/":"");
}
inline Vec vector3(const std::array<float,3>& a) {return {a[0],a[1],a[2]};}
inline VehicleSpec vehicle(const Record& r,bool walkable,SessionAssets* assets=nullptr) {
    check(r.require("role")== (walkable?"8x8":"4x4"),r.id+" incompatible chassis");
    VehicleSpec s=walkable ? carrier : utility;
    s.dryKg=float(r.number("mass_kg",100,100000));
    auto graph=Assembly::compile(r);
    int axles=0;
    std::set<int> seats,boxes,doors,wheels;
    for(auto& p:graph.parts) {
        std::string key="part."+p.id+".";
        if(p.type=="axle") {
            ++axles;
            auto value=[&](const char* field,double lo,double hi){return float(r.number(key+field,lo,hi));};
            s.radius=value("radius_m",.1,1.5);
            s.width=value("width_m",.05,1.5);
            s.wheelKg=value("wheel_kg",1,1000);
            s.pressure=value("pressure_kpa",10,2000);
            s.reduced=value("reduced_kpa",10,s.pressure);
            s.brake=value("brake_nm",0,100000);
            s.parking=value("parking_nm",0,100000);
            s.secondSteer=value("second_steer_rad",0,1.5);
            s.reduction=value("low_ratio",1,20);
            auto& drive=graph.parts.at(p.input);
            auto& engine=graph.parts.at(drive.input);
            s.fuelLitres=graph.parts.at(engine.input).litres;
            s.finalDrive=drive.ratio;
            s.idleRpm=engine.idle; s.maxRpm=engine.maximum;
            s.torque=engine.torque;
            s.ambientC=engine.cold; s.operatingC=engine.hot; s.thermalSeconds=engine.seconds;
            s.idleLph=engine.idleBurn; s.loadedLph=engine.burn;
        } else if(p.type=="wheel") {
            int i=r.integer(key+"slot",0,s.count-1);
            check(wheels.insert(i).second,r.id+" duplicate wheel slot");
            s.mounts[i]=vector3(p.centre);
        } else if(p.type=="seat") {
            int i=r.integer(key+"slot",0,s.capacity-1);
            static const char* names[]{"driver","commander","gunner","passenger"};
            check(seats.insert(i).second && r.require(key+"role")==names[int(s.role(i))],r.id+" invalid station "+p.id);
            s.seats[i]=vector3(p.centre);
            if(assets) assets->seats[i]=p.mesh;
        } else if(p.type=="box") {
            int i=r.integer(key+"slot",0,int(s.shell.size())-1);
            check(boxes.insert(i).second,r.id+" duplicate box slot");
            check(*std::min_element(p.half.begin(),p.half.end())>=.02f,r.id+" box half extent below 0.02 m");
            s.shell[i]={vector3(p.centre),vector3(p.half),r.integer(key+"damage",0,2)};
        } else if(p.type=="door") {
            int i=r.integer(key+"slot",0,3);
            check(walkable && doors.insert(i).second,r.id+" invalid hinge");
            if(assets && !p.mesh.empty()) assets->panels[i]=p.mesh;
            s.hinges[i]={vector3(p.centre),float(r.number(key+"angle_rad",.01,3.14)),vector3(p.half)};
        } else check(p.type!="rotor",r.id+" rotors require an aircraft assembly");
    }
    s.modules=int(boxes.size());
    check(axles==1 && int(wheels.size())==s.count && int(seats.size())==s.capacity && s.modules && *boxes.rbegin()==s.modules-1 &&
          (!walkable || doors.size()==4),r.id+" incomplete running gear, seat, panel or hull slots");
    return s;
}
inline constexpr const char* roles[]={"mag","helmet","goggles","radio","compass","aid","water","dressing","tools","reflex","brake","grip","rifle","finder","uniform","vest","pack","fielduniform","fieldvest","fieldpack","ammobox","pressure","tourniquet","splint","seal"};
static_assert(std::size(roles)==std::size(fixtureItems));
struct Mission {
    std::string id,name,world;
    Scene::Layout layout{};
    SessionAssets paths;
    float hour{},rate{};
    VehicleSpec chassis;
    bool hasVehicle=false;
    std::array<std::string,std::size(roles)> names;
    decltype(items) properties=std::to_array(fixtureItems);
    decltype(launchSpeed) speeds{};
    decltype(cartridgeGrams) masses{};
    int interval{},reload{};
    Mission(const Catalog& c,const Record& mission) {
        id=mission.id; name=mission.require("name");
        hour=float(mission.number("hour",0,24));
        rate=float(mission.number("hours_per_second",0,24));
        auto& kit=c.link(mission,"loadout","loadout");
        for(size_t i=0;i<properties.size();++i) {
            auto& r=c.link(kit,std::string("item.")+roles[i],"item");
            check(r.require("role")==roles[i],r.id+" incompatible with "+roles[i]);
            names[i]=r.require("name");
            if(!r.get("model").empty()) paths.gear[int(i)]=resource(c,r,"model");
            auto& prop=properties[i];
            prop.grams=r.integer("grams",0,100000);
            prop.volume=r.integer("volume_dl",0,10000);
            if(prop.litres10) {
                prop.litres10=r.integer("capacity_dl",1,10000);
                prop.fetchTicks=r.integer("access_ticks",0,6000);
            }
            if(prop.rounds) r.integer("rounds",prop.rounds,prop.rounds);
            if(i==size_t(Item::rifle)) {
                interval=r.integer("interval_ticks",Rifle::minimumInterval,6000);
                reload=r.integer("reload_ticks",30,6000);
                for(int a:{1,2}) {
                    auto& ammo=c.link(r,a==1?"ball":"tracer","ammunition");
                    masses[a]=ammo.integer("grams",1,1000);
                    speeds[a]=float(ammo.number("speed_mps",1,3000));
                }
            }
        }
        auto& w=c.link(mission,"world","world");
        world=w.id;
        static const std::map<std::string,Scene::Layout> layouts{
            {"grid",Scene::Layout::grid},{"depot",Scene::Layout::depot},{"range",Scene::Layout::range},
            {"finland",Scene::Layout::finland},{"island",Scene::Layout::island}};
        auto key=w.require("layout");
        check(layouts.contains(key),world+" unsupported layout "+key);
        layout=layouts.at(key);
        paths.seed=w.integer("seed",0,2147483647);
        paths.terrain=resource(c,w,"terrain");
        for(auto& [field,value]:w.values) if(field.starts_with("part.") && field.ends_with(".type")) {
            auto k=field.substr(0,field.size()-4);
            check(value=="box" && paths.blocks.size()<256,w.id+" unsupported world part");
            auto n=[&](const char* f,double low,double high){return float(w.number(k+f,low,high));};
            paths.blocks.push_back({n("x",-500,500),n("y",-100,500),n("z",-500,500),
                n("hx",.02,100)*2,n("hy",.02,100)*2,n("hz",.02,100)*2,unsigned(w.integer(k+"colour",0,0xffffff))});
        }
        if(key=="island") {
            paths.survey=resource(c,w,"survey");
            paths.channel=float(w.number("channel_x",-450,450));
        }
        bool winter=key=="island" || key=="finland";
        if(winter) {
            auto& forest=c.link(w,"forest","vegetation");
            paths.density=float(forest.number("density",0,1));
            paths.scale=float(forest.number("scale",.25,3));
            paths.trees=resource(c,forest,"trees",true);
        }
        if(winter || key=="grid") {
            hasVehicle=true;
            auto& v=c.link(w,"vehicle","vehicle");
            chassis=vehicle(v,winter,&paths);
            paths.vehicle=v.get("model").empty()?"":resource(c,v,"model");
        }
    }
    // A session owns one binding. Legacy consumers use role indices.
    void install() const {
        resources=paths;
        if(hasVehicle) (chassis.walkable?carrier:utility)=chassis;
        items=properties;
        static decltype(names) labels;
        labels=names;
        for(size_t i=0;i<items.size();++i) items[i].name=labels[i].c_str();
        cartridgeGrams=masses; launchSpeed=speeds;
        Rifle::interval=interval; Rifle::reloadTime=reload;
        Rifle::removeAt=reload*74/100; Rifle::resumeAt=reload/2; Rifle::insertAt=reload*26/100;
    }
};
struct Library {
    Catalog catalog;
    std::map<std::string,Mission> missions;
    std::map<std::string,Assembly> assemblies;
    explicit Library(const fs::path& primary="assets/package.json",const fs::path& extra={}) {
        catalog.load(primary);
        if(!extra.empty()) for(auto& file:manifests(extra)) catalog.load(file);
        catalog.compile();
        for(auto& [id,r]:catalog.records) {
            auto kind=r.get("kind");
            if(kind=="mission") missions.try_emplace(id,catalog,r);
            else if(kind=="assembly") assemblies.emplace(id,Assembly::compile(r));
            else if(kind=="vehicle") vehicle(r,r.get("role")=="8x8");
            else check(kind=="resource" || kind=="item" || kind=="ammunition" || kind=="world" ||
                       kind=="loadout" || kind=="vegetation",id+" unknown kind "+kind);
        }
        check(!missions.empty(),"No playable missions");
    }
};
}
