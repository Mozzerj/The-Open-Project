// The M08 runner checks package inheritance, detached bodies, callbacks,
// campaign records and the public subset received on a late join.
#include "../../src/range/content.hpp"
#include "../../src/range/replication.hpp"
#include "../../src/engine/persistence/state.hpp"
#include "../../src/range/vehicle_view.hpp"
#include <iostream>
using namespace top::range;
using top::content::check;
int main(int argc,char** argv) try {
    data::Library library("assets/package.json",{},false);
    auto car=library.catalog.lookup("core.utility","vehicle");
    auto build=[](auto record) {
        return std::make_shared<VehicleSpec>(data::vehicle(record,record.get("entry")=="walk"));
    };
    auto chassis=build(car);
    auto make=[](auto spec) {
        return Truck(spec->walkable?VehicleType::walk:VehicleType::direct,{1,.89f,23},spec);
    };
    for(auto mode:{"disabled","threshold","components"}) {
        auto r=car;
        r.values["damage_mode"]=mode;
        r.values["part.engine.armour"]="0.2";
        auto v=make(build(r));
        v.impact(1,.1f);
        check(v.condition[1]==1,"Armour");
        v.impact(1,2);
        check((v.condition[0]==0)==(r.values["damage_mode"]=="threshold"),"Threshold mode");
        check((v.condition[1]==0)==(r.values["damage_mode"]=="components"),"Component mode");
    }
    // Use the same damage layer on an assembly without wheels or a flight model.
    auto rotor=make(library.benches.at("core.helicopter"));
    int blade=rotor.spec().damage.index("main");
    check(rotor.output(blade)>0,"Unpowered rotor");
    rotor.impact(blade,3);
    check(!rotor.output(blade) && rotor.loose.size()==1 && rotor.condition[1]==1,"Independent rotor");
    auto invalid=car;
    invalid.values["part.box1.target"]="bad";
    bool refused=false;
    try {build(invalid);} catch(const std::runtime_error&) {refused=true;}
    check(refused,"Unknown zone accepted");
    auto panel=make(build(library.catalog.lookup("core.carrier","vehicle")));
    panel.impact(panel.panelSlot(0),.1f);
    check(panel.function(panel.panelSlot(0))==1,"Door armour ignored");
    panel.impact(panel.panelSlot(0),1.25f);
    check(!panel.usablePanel(0) && !panel.missing(panel.panelSlot(0)),"Jammed door");
    panel.impact(panel.panelSlot(0),1);
    check(panel.loose.size()==1 && panel.usablePanel(4),"Independent door");
    auto wing=car;
    for(auto id:{"inner","outer","flap","rack"}) {
        std::string prefix=std::string("part.")+id+".";
        wing.values[prefix+"type"]=std::string(id)=="rack"?"rack":"surface";
        wing.values[prefix+"mass_kg"]="8";
        wing.values[prefix+"strength"]="1.5";
        wing.values[prefix+"x"]="3";
        for(auto axis:{"hx","hy","hz"}) wing.values[prefix+axis]=".15";
    }
    wing.values["part.outer.parent"]="inner";
    wing.values["part.flap.parent"]="outer";
    wing.values["part.rack.parent"]="outer";
    auto hollow=wing;
    for(int i=0;i<chassis->modules;++i)
        hollow.values["part.box"+std::to_string(i)+".target"]="outer";
    refused=false;
    try {build(hollow);} catch(const std::runtime_error&) {refused=true;}
    check(refused,"Empty surviving chassis accepted");
    auto magazine=wing;
    magazine.values["part.flap.type"]="ammunition";
    magazine.values["part.flap.resource"]="1";
    magazine.values["part.flap.heat"]=".35";
    magazine.values["part.flap.ignition"]=".3";
    auto secondary=make(build(magazine));
    int store=secondary.spec().damage.index("flap");
    int support=secondary.spec().damage.index("outer");
    secondary.impact(store,.5f);
    secondary.damageStep(.01f);
    float initial=secondary.function(support);
    secondary.damageStep(.01f);
    check(initial<1 && initial==secondary.function(support) && secondary.sections[store].spent,"Secondary damage repeated");
    auto plane=make(build(wing));
    auto& profile=plane.spec().damage;
    float mass=plane.mass;
    plane.body.velocity={3,1,2};
    plane.impact(profile.index("flap"),2);
    plane.impact(profile.index("outer"),2);
    plane.impact(profile.index("outer"),2);
    check(plane.validPieces() && plane.loose.size()==2 && plane.loose[1].kg==16 &&
          plane.loose[0].body.velocity==plane.body.velocity && plane.mass==mass-24 &&
          plane.missing(profile.rack) && !plane.missing(profile.index("inner")),"Nested separation");
    auto full=make(build(wing));
    full.impact(profile.index("outer"),2);
    check(full.loose.size()==1 && full.loose[0].kg==24 && full.validPieces(),"Child transfer");
    auto rack=make(build(wing));
    Scene cargoWorld(Scene::Layout::grid,false);
    RangeState loaded(nullptr,false);
    loaded.initialise(cargoWorld.world);
    loaded.vehicles.enabled=true;
    loaded.vehicles.truck=std::move(rack);
    auto& host=loaded.vehicles.truck;
    auto& box=loaded.objects.emplace_back();
    box.secured=true;
    box.host=96001;
    box.flags=storage;
    host.cargo=int(loaded.objects.size()-1);
    auto contents=loaded.inventory;
    host.impact(profile.index("outer"),2);
    CrewIndex crew;
    crew.build(1,loaded.actors,{});
    CrewStep{loaded.vehicles,cargoWorld.world,cargoWorld.collision,loaded.player,loaded.health,
             loaded.actors,loaded.inventory,loaded.objects}.finish(crew);
    check(host.cargo==-1 && !box.secured && box.host==96001 && loaded.inventory==contents,"Rack inventory");
    auto cooled=wing;
    cooled.values["suppression"]="1";
    auto protectedCar=make(build(cooled));
    protectedCar.impact(2,1);
    for(int i=0;i<120;++i) protectedCar.damageStep(.01f);
    check(!protectedCar.sections[2].fire && protectedCar.suppressant<1,"Suppression");
    Scene scene(Scene::Layout::grid,false);
    VehiclePhysics fleet;
    fleet.enabled=true;
    fleet.truck=make(chassis);
    auto& v=fleet.truck;
    v.impact(3,1.1f);
    check(!v.missing(3) && !v.condition[3],"Dead wheel must stay attached");
    v.impact(3,1.5f);
    check(v.missing(3) && v.loose.size()==1,"Wheel did not detach");
    auto origin=v.loose.front().body.pose.o;
    for(int i=0;i<80;++i) fleet.step(scene.world,{},{});
    check(!v.wheels[0].contact && origin!=v.loose.front().body.pose.o && v.wheels[1].contact,"Wheel contact");
    Bytes bytes;
    StateArchive{bytes,false}.field(v);
    auto restored=make(chassis);
    StateArchive{bytes,true}.field(restored);
    check(restored==v,"Damage restore");
    lan::Packet sender;
    sender.damage(v,false);
    lan::Packet receiver(sender.words.data(),int(sender.words.size()*4));
    auto guest=make(chassis);
    receiver.damage(guest,false);
    receiver.finish();
    check(guest.missing(3) && guest.wheelFrame(0)==v.wheelFrame(0) && guest.condition[3]==1,"Public damage");
    VehiclePhysics reload;
    reload.enabled=true;
    reload.truck=restored;
    reload.prepare(scene.world);
    reload.restoreSuspension(fleet.suspensionState());
    reload.step(scene.world,{},{});
    check(!reload.truck.wheels[0].contact && reload.truck.loose.size()==1,"Restored contact");
    MissionProgram program;
    program.name="Damage";
    program.source=R"(mission.onStart(s=>{
        const wheel=mission.vehiclePart(s.vehicle,"wheel0");
        if(!wheel.detached || wheel.condition!==0) throw Error("missing part state");
    });)";
    MissionScript{}.advance(program,{0,0,0,0,0,v.host,&fleet});
    if(argc==3) {
        data::Library staged(argv[1],"",false);
        auto& mission=staged.missions.at(argv[2]);
        BindingScope selected(mission.resolve());
        Scene island(mission.layout,false);
        mission.prepare(island);
        RangeState state(nullptr,false);
        state.initialise(island.world);
        auto& truck=state.vehicles.truck;
        auto name=truck.spec().damage.index("wheel0");
        check(name>=0,"Expected release wheel");
        truck.impact(name,4);
        for(int i=0;i<40;++i) check(state.tick(island.world,island.collision,{}),"Meridia tick");
        check(truck.missing(name) && !truck.wheels[0].contact,"Meridia wheel");
        std::cout<<mission.id<<" detached wheel, mass "<<truck.mass<<std::endl;
    }
    std::cout<<"PASS component modes, panels, nested sections, suppression, Jolt, save, late join and JS\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<std::endl;return 1;}
