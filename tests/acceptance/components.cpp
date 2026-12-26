// M08 compares official and inherited model-free packages through the real
// resolver. Keep timing and synthetic workloads out of the game loop.
#include "../../src/range/content.hpp"
#include "../../src/engine/persistence/campaign.hpp"
#include <iostream>
using namespace top::range;
namespace fs=std::filesystem;
using top::content::check;
using Clock=std::chrono::steady_clock;

static auto exercise(data::Mission& mission) {
    mission.install();
    auto scene=std::make_unique<Scene>(mission.layout,false);
    mission.prepare(*scene);
    auto state=std::make_unique<RangeState>(nullptr,scene->world.casualty);
    state->initialise(scene->world);
    auto start=Clock::now();
    for(int i=0;i<120;++i) check(state->tick(scene->world,scene->collision,{}),"Authority stopped");
    std::cout<<mission.id<<" ticks=120 characters="<<state->actors.size()<<" vehicles="<<state->vehicles.size()
             <<" us/tick="<<std::chrono::duration<double,std::micro>(Clock::now()-start).count()/120<<std::endl;
    Bytes data;
    StateArchive{data,false}.state(*state,scene->world);
    return data;
}
int main() try {
    auto root=fs::temp_directory_path()/("components-"+std::to_string(Clock::now().time_since_epoch().count()));
    check(fs::create_directory(root),"Temporary package directory");
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
    std::ofstream(root/"test.json")<<R"({"id":"sample","version":"1","requires":{"core":"1"},
      "definitions":{"variant":{"preset":"core.grid","name":"Renamed range"},
      "clinic":{"preset":"core.trauma","seal_enabled":false},
      "person":{"preset":"core.human","body_kg":94,"medicine":"sample.clinic"},
      "mounted":{"preset":"core.grid","loadout":"core.mounted_kit","character":"sample.person"},
      "token":{"kind":"item","name":"Model-free item","grams":90,"volume_dl":1},
      "kit":{"preset":"core.kit","stock.500":"sample.token cargo 019"},
      "empty":{"preset":"core.grid","loadout":"sample.kit"}}})";
    data::Library lib("assets/package.json",root,false);
    auto original=exercise(lib.missions.at("core.grid"));
    check(original==exercise(lib.missions.at("sample.variant")),"Package changed state");
    check(original!=exercise(lib.missions.at("sample.empty")),"Missing model-free item");
    auto& mounted=lib.missions.at("sample.mounted");
    exercise(mounted);
    check(infantry::person().massKg==94 && treatments().size()==4 &&
          std::none_of(treatments().begin(),treatments().end(),[](auto p){return p.action==Action::seal;}),"Profile");
    Inventory kit;
    auto find=[&](std::string_view key) {
        for(int i=0;i<kit.count();++i) if(kit.record(i)->key==key) return i;
        throw std::runtime_error(std::string(key));
    };
    int pouch=find("core.mag_pouch"), grenade=find("core.grenade");
    auto vest=kit.where(pouch),dest=contentsOf(pouch);
    int mass=kit.load(),volume=kit.used(vest);
    for(int id:{1,2}) check(kit.move({id,kit.where(id),vest},false)==Result::ok &&
        kit.where(id)==dest,"Fitted magazine placement");
    check(kit.load()==mass && kit.used(vest)<volume,"Mount counted as general storage");
    check(Resources{-3,vest.host}.clashes(Resources{-1,1},&kit),"Ancestor reservation");
    check(!Resources{-3,1}.clashes(Resources{-1,2},&kit),"Independent siblings");
    Bytes snapshot;
    StateArchive{snapshot,false}.field(kit);
    Inventory restored;
    (void)restored.load();
    StateArchive{snapshot,true}.field(restored);
    check(restored==kit && restored.load()==mass && restored.where(2)==dest,"Loaded pouch restore");
    auto before=kit;
    check(kit.move({3,kit.where(3),dest},false)==Result::full &&
          kit.move({grenade,kit.where(grenade),dest},false)==Result::incompatible && before==kit,"Failed transfer changed inventory");
    GroundAccess access;
    access.placement=Vec{};
    check(kit.move({pouch,vest,Store::ground},false,access)==Result::ok && kit.where(1)==dest &&
          kit.load()==mass-kit.ownMass(pouch)-kit.ownMass(1)-kit.ownMass(2),"Loaded pouch drop");
    access.nearby.add(pouch);
    check(kit.move({pouch,Store::ground,vest},false,access)==Result::ok && kit.load()==mass,"Loaded pouch recovery");
    Projectiles shots;
    for(int i=0;i<32;++i) shots.launch({float(i),0,0},{1,0,0});
    check(shots.rounds.size()==32,"Live projectiles overwritten");
    Bytes burst;
    StateArchive{burst,false}.field(shots);
    Projectiles resumed;
    StateArchive{burst,true}.field(resumed);
    check(resumed==shots,"Projectile restore");
    shots.rounds[12].ticks=0;
    shots.launch({42,0,0},{1,0,0});
    check(shots.rounds.size()==32 && shots.rounds[12].position.x==42,"Expired slot reuse");
    for(int host:{Store::player,Store::supply,-3,-4}) for(bool distribution:{false,true})
        check(kit.load(distribution,host)==kit.Equipment::load(distribution,host),"Wearer mass disagrees with reference");
    auto car=lib.catalog.lookup("core.utility","vehicle");
    for(int i=4;i<12;++i) {
        auto prefix="part.chair"+std::to_string(i)+".";
        for(auto key:{"type","x","y","z","role","facing_rad"})
            car.values[prefix+key]=car.require(std::string("part.seat3.")+key);
        car.values[prefix+"slot"]=std::to_string(i);
        car.values[prefix+"z"]=std::to_string(-i*.5f);
    }
    car.values["part.chair11.parent"]="chair10";
    car.values["part.chair10.parent"]="seat3";
    auto spec=std::make_shared<VehicleSpec>(data::vehicle(car,false));
    auto& graph=*spec->assembly;
    check(graph.branch(graph.indices.at("seat3")).size()==3,"Nested physical attachment");
    Truck bus(VehicleType::direct,{1,.89f,23},spec);
    bus.occupants.at(11)=Store::player;
    bus.loads.at(11)=95;
    float empty=bus.mass;
    bus.weigh(bus.loads,0);
    check(bus.seat(Store::player)==11 && bus.mass==empty+95,"Large cabin");
    Bytes cabin;
    StateArchive{cabin,false}.field(bus);
    Truck restoredBus(VehicleType::direct,{1,.89f,23},spec);
    StateArchive{cabin,true}.field(restoredBus);
    check(restoredBus==bus,"Cabin restore");
    car.values["part.seat3.parent"]="chair11";
    bool refused=false;
    try {data::vehicle(car,false);} catch(const std::exception& e) {refused=std::string(e.what()).find("cycle")!=std::string::npos;}
    check(refused,"Physical cycle accepted");
    car.values.erase("part.seat3.parent");
    auto six=car;
    for(int i:{4,5}) {
        auto key="part.wheel"+std::to_string(i)+".";
        six.values[key+"type"]="wheel";
        six.values[key+"slot"]=std::to_string(i);
        six.values[key+"x"]=i==4?"0.81":"-0.81";
        six.values[key+"y"]="-0.08";
        six.values[key+"z"]="0";
    }
    std::erase_if(car.values,[](auto& kv){return kv.first.starts_with("part.wheel3.");});
    car.values["part.wheel2.x"]="0";
    Scene grid(Scene::Layout::grid,false);
    for(auto& variant:{car,six}) {
        auto chassis=std::make_shared<VehicleSpec>(data::vehicle(variant,false));
        VehiclePhysics physics;
        physics.enabled=true;
        physics.truck=Truck(VehicleType::direct,{1,.89f,23},chassis);
        DriveInput start;
        start.ignition=start.parking=true;
        physics.step(grid.world,start,{});
        for(int i=0;i<300;++i) physics.step(grid.world,{.92f},{});
        check(physics.truck.speed()>1 && physics.truck.fuel<chassis->fuelLitres,"Differential drive");
        physics.truck.condition[1]=0;
        physics.step(grid.world,{.92f},{});
        check(!physics.truck.running,"Lost engine remained active");
        physics.truck.condition[1]=1;
        physics.truck.startEngine();
        check(physics.truck.running,"Restored engine failed to restart");
    }
    // Let the rig settle on an unchanged bed, then apply an external edit
    // across the 8 m patch boundary. The parked chassis must follow the bed.
    {
        Soil bed;
        bed.start(grid.world.soilArea);
        grid.world.terrain.soil=&bed;
        VehiclePhysics parked;
        parked.enabled=true;
        parked.truck=Truck(VehicleType::direct,{8,.89f,64});
        DriveInput toggle{};
        toggle.parking=true;
        parked.step(grid.world,toggle,{});
        parked.step(grid.world,toggle,{});
        auto settle=[&] {
            for(int tick=0;tick<800;++tick) {
                parked.step(grid.world,{},{});
                bed.pending.clear();
            }
            return parked.truck.body.pose.o.y;
        };
        float height=settle();
        for(int i=0;i<parked.truck.spec().count;++i) {
            auto at=parked.truck.wheels[i].pose.o;
            bed.submit({at,{0,0,1},1.f,.9f,60000,3,.5f});
        }
        bed.commit();
        check(!bed.tiles.empty() && settle()<height-.001f,"Parked suspension missed terrain edit");
        grid.world.terrain.soil=nullptr;
    }
    std::cout<<"PASS shared components\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
