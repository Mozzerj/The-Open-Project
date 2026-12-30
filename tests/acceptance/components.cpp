// M08 compares official and inherited model-free packages through the real
// resolver. Keep timing and synthetic workloads out of the game loop.
#include "../../src/range/content.hpp"
#include "../../src/engine/persistence/campaign.hpp"
#include <iostream>
#include "../contact_load.hpp"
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
      "bare":{"preset":"core.grid","provider.loadout":"disabled","provider.script":"disabled","actors":false},
      "clinic":{"preset":"core.trauma","seal_enabled":false},
      "person":{"preset":"core.human","body_kg":94,"medicine":"sample.clinic"},
      "mounted":{"preset":"core.grid","loadout":"core.mounted_kit","character":"sample.person"},
      "token":{"kind":"item","name":"Model-free item","grams":90,"volume_dl":1},
      "kit":{"preset":"core.kit","stock.500":"sample.token cargo 019"},
      "empty":{"preset":"core.grid","loadout":"sample.kit"}}})";
    data::Library lib("assets/package.json",root,false);
    data::Library index("assets/package.json",root,false,{},{},true);
    data::Library bare(index.catalog,"sample.bare",false,false);
    check(!bare.catalog.packages.contains("arms") && !exercise(bare.missions.at("sample.bare")).empty(),
          "Disabled equipment failed to simulate or archive");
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
        check(contactLoadResponse(*chassis),"Wheel pressure or slip response");
        VehiclePhysics physics;
        physics.enabled=true;
        physics.truck=Truck(VehicleType::direct,{1,.89f,23},chassis);
        DriveInput start;
        start.ignition=start.parking=true;
        physics.step(grid.world,start,{});
        for(int i=0;i<300;++i) physics.step(grid.world,{.throttle=.92f},{});
        check(physics.truck.speed()>1 && physics.truck.fuel<chassis->fuelLitres,"Differential drive");
        physics.truck.condition[1]=0;
        physics.step(grid.world,{.throttle=.92f},{});
        check(!physics.truck.running,"Lost engine remained active");
        physics.truck.condition[1]=1;
        physics.truck.startEngine();
        check(physics.truck.running,"Restored engine failed to restart");
    }
    // Model-free tracks and couplers use the public compiler, including
    // layouts larger than the original eight-wheel checkpoint.
    auto tracked=six;
    for(int i=6;i<10;++i) {
        auto key="part.wheel"+std::to_string(i)+".";
        tracked.values[key+"type"]="wheel";
        tracked.values[key+"slot"]=std::to_string(i);
        tracked.values[key+"x"]=i%2?"-0.81":"0.81";
        tracked.values[key+"y"]="-0.08";
        tracked.values[key+"z"]=i<8?"0.71":"-0.71";
    }
    tracked.values["part.drive.track_pitch_m"]="0.71";
    for(auto name:{"hitch","drawbar"}) {
        tracked.values[std::string(name)+"_x"]="0";
        tracked.values[std::string(name)+"_y"]="0";
        tracked.values[std::string(name)+"_z"]=std::string(name)=="hitch"?"-3":"3";
    }
    auto tractor=std::make_shared<VehicleSpec>(data::vehicle(tracked,false));
    check(contactLoadResponse(*tractor),"Track pressure or slip response");
    auto invalid=tracked;
    invalid.values["part.wheel9.x"]="0.81";
    refused=false;
    try { data::vehicle(invalid,false); } catch(const std::runtime_error&) { refused=true; }
    check(refused,"Broken track pair accepted");
    tracked.values.erase("part.drive.track_pitch_m");
    auto trailer=std::make_shared<VehicleSpec>(data::vehicle(tracked,false));
    auto train=[&](World& world,float x,float z,bool soil) {
        VehiclePhysics fleet;
        fleet.enabled=true;
        fleet.truck=Truck(VehicleType::direct,{x,.89f,z},tractor);
        check(fleet.truck.wheels.size()==10,"Track contacts");
        for(int i=1;i<=2;++i) {
            fleet.others.emplace_back(VehicleType::direct,Vec{x,.89f,z-i*6},trailer);
            fleet.at(i).host+=i;
            fleet.couple(i,i-1);
        }
        fleet.at(2).weigh({},500);
        bool blocked=false;
        try { fleet.couple(0,2); } catch(const std::invalid_argument&) { blocked=true; }
        check(blocked,"Cyclic coupling");
        DriveInput begin{};
        begin.ignition=begin.parking=true;
        fleet.step(world,begin,{});
        for(int i=0;i<350;++i) {
            fleet.step(world,{.throttle=1,.steer=i>250?.32f:0.f},{});
            if(soil) world.terrain.soil->commit();
        }
        auto& lead=fleet.truck;
        std::cout<<"Train speed "<<lead.speed()<<" yaw axis "<<lead.body.pose.z.x<<std::endl;
        if(soil && world.soilArea.material(x,z)==SurfaceType::deep)
            check(lead.speed()<.2f && !world.terrain.soil->tiles.empty(),"Expected deep bog");
        else check(lead.speed()>.2f && fleet.at(2).speed()>.1f && !fleet.at(1).running,"Towed drive");
        for(int i=1;i<=2;++i)
            check(infantry::length(fleet.at(i-1).body.pose.point(*tractor->hitch)-
                  fleet.at(i).body.pose.point(*trailer->drawbar))<.1f,"Hitch separation");
        if(soil) return;
        VehiclePhysics replay;
        replay.enabled=true;
        replay.truck=lead;
        replay.others=fleet.others;
        replay.prepare(world);
        replay.restoreSuspension(fleet.suspensionState());
        float speed=lead.speed();
        for(int i=0;i<120;++i) {
            fleet.step(world,{.brake=1},{});
            replay.step(world,{.brake=1},{});
            check(fleet==replay,"Coupled restore diverged");
        }
        check(lead.speed()<speed,"Trailer brake");
        for(int i=0;i<240;++i) {
            DriveInput reverse{};
            reverse.reverse=true;
            fleet.step(world,reverse,{});
        }
        check(lead.direction<0 && lead.body.velocity.z<0 && fleet.at(2).body.velocity.z<0,"Trailer reverse");
        fleet.step(world,{.throttle=1},{});
        check(lead.gear==0,"Tracked reverse clutch stayed engaged under braking");
        fleet.couple(2,-1);
        check(fleet.at(2).park && fleet.at(2).tow<0,"Trailer release");
    };
    Scene road(Scene::Layout::flat,false);
    // The mounted mission adds range obstacles even to a flat scene.
    road.world.solids.clear();
    road.world.dynamic={};
    train(road.world,8,-30,false);
    for(int broken:{0,1,2}) {
        VehiclePhysics test;
        test.enabled=true;
        test.truck=Truck(VehicleType::direct,{0,.89f,-40},tractor);
        for(int i=0;i<broken;++i) test.truck.condition[3+i]=0;
        DriveInput begin{};
        begin.ignition=begin.parking=true;
        test.step(road.world,begin,{});
        for(int i=0;i<180;++i) test.step(road.world,{.throttle=1},{});
        std::cout<<"Broken belts "<<broken<<" speed "<<test.truck.speed()<<std::endl;
        if(!broken) {
            for(int i=0;i<100;++i) test.step(road.world,{.throttle=.65f,.steer=.8f},{});
            check(std::abs(test.truck.body.pose.z.x)>.05f,"No differential steering");
        }
        check(broken==2 ? test.truck.speed()<.1f : test.truck.speed()>.1f,"Track damage drive");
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
        train(grid.world,8,64,true);
        train(grid.world,0,56,true);
        grid.world.terrain.soil=nullptr;
    }
    std::cout<<"PASS shared components\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
