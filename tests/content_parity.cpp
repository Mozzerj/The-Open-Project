// The regression runner compares equivalent official and community drives here.
// Benchmark supplies identical input to the actual Jolt simulation.
#include "../src/range/benchmark.hpp"
#include "../src/range/effects.hpp"
#include "../src/range/content.hpp"
#include "../src/game/ui/menu_scene.hpp"
#include "../src/peak_memory.hpp"
#include "../src/range/mission_progress.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <future>
#include <tuple>

using namespace top::range;
using top::content::check;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
using Ms=std::chrono::duration<double,std::milli>;

static auto drive(const data::Mission& mission) {
    mission.install();
    auto start=Clock::now();
    auto scene=std::make_unique<Scene>(mission.layout);
    mission.prepare(*scene);
    auto test=std::make_unique<Benchmark>(*scene);
    auto ready=Clock::now();
    for(int i=0;i<600;++i) test->step();
    for(int i=0;i<352;++i) test->board(i);
    for(int i=0;i<500;++i) test->drive();
    auto end=Clock::now();
    const auto& v=test->state.vehicles.truck;
    std::cout<<mission.id<<" scene_ms="<<Ms(ready-start).count()<<" simulation_ms="<<Ms(end-ready).count()
             <<" vertices="<<scene->mesh.size()<<" peak_bytes="<<top::peak_resident_bytes()
             <<" rpm="<<v.rpm<<" fuel="<<v.fuel<<" temperature="<<v.temperatureC<<'\n';
    check(v.running && v.temperatureC>v.spec().ambientC && v.fuel<v.spec().fuelLitres,"No engine activity");
    return std::tuple{v.body,v.fuel,v.temperatureC,v.rpm,scene->mesh.size(),scene->world.solids.size()};
}
int main() {
    auto dir=fs::temp_directory_path()/("top-parity-"+std::to_string(Clock::now().time_since_epoch().count()));
    check(fs::create_directory(dir),"Cannot create parity fixture");
    struct Cleanup {
        fs::path root;
        ~Cleanup(){std::error_code error; fs::remove_all(root,error);}
    } cleanup{dir};
    std::ofstream(dir/"park.js")<<"mission.onStart(()=>{mission.camera(2,2,1,0,0);mission.drive(0,0,1);});";
    std::ofstream(dir/"copy.json")<<R"({
        "id":"copy","version":"1","requires":{"core":"1"},
        "definitions":{
            "parkcode":{"kind":"resource","path":"park.js"},
            "park":{"preset":"core.winter_track","script":"copy.parkcode"},
            "salvo":{"preset":"core.incoming","tick":1812,"aim":"0 0 0"},
            "preview":{"preset":"core.winter_track","burst.01":"copy.salvo","burst.02":"","burst.03":"","headlights":false},
            "team":{"preset":"core.team","member.03.id":77,"member.03.behaviour":"guard",
                    "member.03.x":8,"member.03.z":12,"member.03.yaw":0,
                    "member.03.faction":"core.friendly","member.03.issue":1},
            "green":{"preset":"core.signal","green":1,"red":0.1,"duration_ticks":100},
            "launch":{"kind":"flare_launch","emitter":"copy.green","tick":50,
                       "position_x":0,"position_y":5,"position_z":0,"velocity_x":0,"velocity_y":10,"velocity_z":0},
            "chips":{"preset":"core.metal_sparks","count":12},
            "powder":{"preset":"core.impact_snow","cloud_m":0.51,"pitch":1.9},
            "fog":{"preset":"core.screen","decay":0.41},
            "mist":{"kind":"air_source","medium":"smoke","tick":200,"duration_ticks":90,"x":0,"y":2,"z":6},
            "effects":{"preset":"core.impacts","screen":"copy.fog","sparks":"copy.chips","material.snow":"copy.powder"},
            "group":{"preset":"core.grid","air.example":"copy.mist","roster":"copy.team","flare.test":"copy.launch","effects":"copy.effects"},
            "convoy":{"preset":"core.grid_world","vehicle.02.definition":"core.utility",
                      "vehicle.02.x":1,"vehicle.02.z":32},
            "fleet":{"preset":"core.grid","world":"copy.convoy"},
            "wrap":{"kind":"item","name":"Trauma wrap","grams":80,"volume_dl":1,
                    "treatments":"dressing pressure"},
            "part":{"kind":"item","name":"Barrel adapter","socket":"muzzle","grams":20,
                    "volume_dl":1,"attachment_recoil":0.65},
            "adapter":{"preset":"core.kit","stock.015":"copy.part muzzle 017",
                       "stock.500":"copy.wrap cargo 019"},
            "gear":{"preset":"core.grid","loadout":"copy.adapter"},
            "minimal":{"kind":"loadout","crate_dl":10,"stock.0":"core.helmet head player"},
            "solo":{"preset":"core.grid","actors":false,"casualty":false,"loadout":"copy.minimal"},
            "orders":{"preset":"core.grid","at.0":"infantry off simulation freeze","at.1":"infantry on simulation run"},
            "truck":{"preset":"core.carrier","part.upper.impact":"ordinary"},
            "world":{"preset":"core.island_world","vehicle":"copy.truck"},
            "mission":{"preset":"core.island","world":"copy.world"},
            "engine":{"preset":"core.carrier","part.tank.litres":90,"part.engine.ambient_c":-10,
                      "part.engine.loaded_lph":45,"part.engine.thermal_seconds":10},
            "alt":{"preset":"core.island_world","vehicle":"copy.engine"},
            "cold":{"preset":"copy.mission","world":"copy.alt"}
        }})";
    {
        // Same folder, same runtime, no external interpreter on the search path.
        auto root=dir/"profile";
        auto sample=root/"Missions/Outpost";
        fs::create_directories(sample.parent_path());
        fs::copy("assets/templates/Outpost",sample,fs::copy_options::recursive);
        data::Library library("assets/package.json",root/"Mods");
        auto& m=library.missions.at("outpost.exercise");
        m.install();
        auto scene=std::make_unique<Scene>(m.layout,false);
        m.prepare(*scene);
        auto test=std::make_unique<Benchmark>(*scene);
        test->step();
        check(test->state.script.objective=="Score 20 points","Mission module load");
        test->state.score.total=22;
        test->step();
        check(test->state.script.objective=="Training complete","Score callback");
        MissionProgress save(m.script.get(),root/"saves");
        save.publish(test->state.script.snapshot,1);
        MissionProgress loaded(m.script.get(),root/"saves");
        scene->world.initialProgress=std::make_shared<const std::string>(loaded.saved());
        auto resumed=std::make_unique<Benchmark>(*scene);
        resumed->step();
        check(resumed->state.score.total==0 && resumed->state.script.objective=="Training complete" &&
              resumed->state.script.snapshot.find("22")!=std::string::npos,"Progress must exclude physical state");
        auto reload=[&](std::string code) {
            auto candidate=std::make_shared<MissionProgram>(*m.script);
            candidate->source=code;
            resumed->state.reloadPreview(scene->world,candidate);
        };
        bool locked=false;
        try { reload(""); } catch(const std::runtime_error&) { locked=true; }
        check(locked,"Live script editing outside preview");
        scene->world.preview=true;
        bool rejected=false;
        try { reload("bad syntax ;"); } catch(const std::runtime_error&) { rejected=true; }
        check(rejected && scene->world.script==m.script,"Failed preview replaced live code");
        reload("mission.onStart(()=>mission.objective(String(mission.get('best'))))");
        resumed->step();
        check(resumed->state.script.objective=="22","Replacement lost state");
        reload("mission.onStart(()=>{mission.hold([1,2]);mission.move(2,[[2.35,11.55]])})");
        auto before=resumed->state.actors.get(2).feet();
        for(int i=0;i<140;++i) resumed->step();
        auto after=resumed->state.actors.get(2).feet();
        check(after.z<before.z-1 && resumed->state.script.routes.at(2).next==1,"Script waypoint");
        reload("mission.onStart(()=>mission.hold([1,2]))");
        for(int i=0;i<20;++i) resumed->step();
        check(resumed->state.script.routes.size()==2,"Script group order");
        scene->world.script=m.script;
        scene->world.preview=false;
        test->step({reset});
        test->step();
        check(test->state.script.objective=="Score 20 points","Script reset");
        data::Library disabled("assets/package.json",root/"Mods",true,{"Missions/Outpost/package.json"});
        check(disabled.missions.size()==2,"Mission profile exclusion");
        MissionProgram p{"timer",R"(
            if(typeof process!=="undefined" || typeof require!=="undefined" || typeof Date!=="undefined") throw Error();
            mission.onEnter(0,0,1,()=>mission.setFrozen(true));
            mission.after(.02,()=>mission.setInfantry(false));
        )",{}};
        MissionScript a,b;
        a.advance(p,{});
        check(a.commands==8,"Zone callback");
        a.advance(p,{2,0,0,0,0,0});
        b.advance(p,{});
        check(a.commands==1 && b.commands==8,"Timer and VM isolation");
        // Exercise both stack address orderings without concurrent VM access.
        std::async(std::launch::async,[&] {
            b.advance(p,{2,0,0,0,0,0});
            check(b.commands==1,"Timer lost during mission handover");
        }).get();
        b.advance(p,{3,0,0,0,0,0});
        check(b.commands==0,"Timer repeated after returning to the menu thread");
        for(auto source:{"import 'os'","import '../missing.js'","const broken ;","mission.onStart(()=>{while(true){}})"}) {
            bool rejected=false;
            try { MissionScript bad; bad.advance({"invalid",source,{}},{}); }
            catch(const std::runtime_error&) { rejected=true; }
            check(rejected,"Invalid or unbounded mission accepted");
        }
    }
    data::Library library("assets/package.json",dir);
    {
        auto& catalog=library.catalog;
        backdrop::Definition demo(library,"copy.preview");
        check(!demo.headlights && demo.bursts.size()==1 && demo.bursts[0].targets.size()==1 &&
              demo.bursts[0].tick==1812 && demo.art.emitters.launches.size()==1,"Inherited menu events");
        backdrop::Scene preview(demo);
        {BindingScope scope(preview.pin); preview.frame(8.5f);}
        check(preview.prop().body.pose.o.z<-10 && preview.state->contacts.tick==850,"Mod live driving");
        check(!library.missions.contains("copy.preview"),"Background visible in Play");
        backdrop::Scene parked({library,"copy.park"});
        {BindingScope scope(parked.pin); parked.frame(8.5f);}
        check(parked.prop().body.pose.o.z>8 && parked.view.camera().x==2,"Package override ignored");
        for(auto code:{"mission.drive(1,0,0,1)","mission.drive(1,0,0,-1)","mission.drive(2,0,0)","mission.drive(0,0,-1)","mission.camera(0,0,0,0,8)","mission.seat(-1,0,0)","mission.vehicleRoute(1,[],3)","mission.vehicleRoute(1,[[0,0]],3,1)"}) {
            PresentationInput target{};
            target.vehicles.resize(1);
            bool rejected=false;
            try {
                MissionScript vm;
                vm.advance({"invalid","mission.onStart(()=>"+std::string(code)+");",{}},
                           {0,0,0,0,0,0,nullptr,nullptr,&target});
            } catch(const std::runtime_error&) {rejected=true;}
            check(rejected,"Invalid presentation command accepted");
        }
        auto bad=catalog.lookup("copy.salvo","scene_burst");
        bad.values["aim"]="0 1";
        bool refused=false;
        try {backdrop::Burst malformed(catalog,bad,60);}
        catch(const std::runtime_error&) {refused=true;}
        check(refused,"Incomplete menu target accepted");
    }
    auto& zones=library.missions.at("copy.mission").chassis.damage.zones;
    check(std::any_of(zones.begin(),zones.end(),[](auto& z){
        return z.id=="upper" && z.impact==DamageZone::Impact::ordinary;
    }),"Per-component impact override");
    {
        auto& group=library.missions.at("copy.group");
        BindingScope setup(group.resolve());
        auto& atmosphere=assets().emitters.air;
        check(atmosphere.enabled && atmosphere.releases.size()==1 && atmosphere.media[0].decay==.41f,"Mod smoke and schedule");
        check(assets().emitters.sparkCount==12,"Mod burst count");
        auto& snow=assets().emitters.impacts.rows[int(Skin::snow)];
        check(snow.cloud==.51f && snow.pitch==1.9f && snow.chip==.025f,"Inherited material response");
        Contacts log;
        Effects fx;
        check(fx.update(log.view()).particles.empty(),"Premature flare");
        log.tick=50;
        auto& at=fx.update(log.view());
        check(at.lights.size()==1 && at.lights[0].colour.y==1 && at.lights[0].colour.x==.1f &&
              at.particles.size()==1 && at.particles[0].point.y==5,"Inherited flare");
        log.tick=90;
        Effects joined;
        auto snapshot=fx.update(log.view()).particles;
        check(snapshot.size()>1 && snapshot.back().point.y>5 &&
              joined.update(log.view()).particles==snapshot,"Join reconstructed different trail");
        log.tick=150;
        check(fx.update(log.view()).particles.empty() && at.lights.empty(),"Flare did not burn out");
        auto climate=std::make_shared<WeatherLayout>();
        climate->side=1; climate->half=10; climate->regions.resize(1);
        Soil soil;
        soil.area.surfaces={SurfaceType::dirt};
        soil.area.columns=soil.area.rows=1;
        soil.weather.begin(climate);
        auto& w=soil.weather.cells.front();
        auto exposed=[&]{return soil.impactSkin({1,0,1},assets().emitters.impacts);};
        w.soil=0;
        check(exposed()==Skin::soil,"Dry soil");
        w.soil=climate->capacity;
        check(exposed()==Skin::mud,"Saturated soil");
        w.ice=5;
        check(exposed()==Skin::ice,"Frozen film");
        w.pond=5;
        check(exposed()==Skin::water,"Standing water");
        w.snow=3;
        check(exposed()==Skin::snow,"Snow hides underlying material");
        log.reset();
        for(unsigned i=1;i<std::size(skinNames);++i)
            log.add({float(i),0,0},Surface::ordinary,0,{0,-300,0},{0,1,0},{Skin(i)});
        auto& all=fx.update(log.view());
        check(all.bursts.size()==2 && all.debris.size()==20 && all.particles.size()==18,"Material dispatch");
        check(all.debris[int(Skin::snow)-1].extent.x==.51f,"Mod cloud size");
        log.reset();
        for(int i=0;i<120;++i) log.add({},Surface::ordinary);
        check(fx.update(log.view()).particles.size()==32,"Local mark limit");
        log.tick=200;
        check(fx.update(log.view()).debris.empty() && all.particles.size()==32,"Independent retention");
        log.tick=9000;
        check(fx.update(log.view()).particles.empty(),"Mark expiry");
        log.reset();
        PhysicalObject door{};
        ContactFace face{Skin::wood};
        face.attach(-1,0,door.frame(),{1,0,0},{1,0,0});
        log.add({1,0,0},Surface::ordinary,0,{-1,0,0},{1,0,0},face);
        door.yaw=1.57f;
        auto& attached=fx.update(log.view(),nullptr,{},ObjectView(&door,1));
        check(attached.particles.size()==1 && attached.particles[0].velocity==door.frame().x &&
              infantry::length(attached.particles[0].point-door.frame().x)<.004f,"Rotated surface mark");
        check(fx.update(log.view()).particles.empty(),"Missing object must hide attached marks");
    }
    {
        auto& m=library.missions.at("copy.fleet");
        m.install();
        auto scene=std::make_unique<Scene>(m.layout,false);
        m.prepare(*scene);
        auto test=std::make_unique<Benchmark>(*scene);
        auto& cars=test->state.vehicles;
        check(cars.size()==2 && cars.at(1).host!=cars.truck.host,"Vehicle identity");
        auto& rear=cars.truck;
        auto& front=cars.at(1);
        auto ray=Queries{scene->world,scene->collision,{}, {},&rear,nullptr,cars.others};
        auto hit=ray.trace({1,1,36},{0,0,-1},8,0,0,true);
        check(infantry::dot(hit.normal,{0,0,1})>.5f,"Vehicle impact normal");
        check(hit.vehicleHost==front.host,"Second vehicle query");
        rear.startEngine();
        rear.park=false;
        std::array<DriveInput,2> input{};
        input[0].throttle=1;
        for(int i=0;i<500;++i) cars.advance(scene->world,input,{});
        check(front.body.pose.o.z>32.05f && rear.body.pose.o.z<front.body.pose.o.z &&
              rear.fuel<front.fuel && !front.running,"Shared collision and independent engines");
        test->step({reset});
        check(cars.size()==2 && cars.at(1).body.pose.o.z==32,"Fleet reset");
        auto& state=test->state;
        auto approach=[](CharacterMotion& m,float z) {
            m.feet={2.8f,0,z+.45f};
            m.yaw=-infantry::pi*.5f;
            m.pitch=-.54f;
        };
        auto guard=state.actors.get(2).host;
        auto m2=state.actors.motion(guard);
        approach(m2,23);
        state.actors.relocate(guard,m2,scene->world);
        approach(state.player,32);
        Input enter,ai;
        enter.use={{cars.at(1).host},Action::drive,state.inventory.revision};
        ai.use={{cars.at(0).host},Action::drive,state.inventory.revision};
        infantry::MotionOrder order{state.actors.handle(2),ai};
        check(state.tick(scene->world,scene->collision,enter,{&order,1}),"Crew tick");
        check(cars.at(1).occupants[0]==Store::player && cars.at(0).occupants[0]==guard &&
              state.player.vehicleHost==cars.at(1).host && state.actors.motion(guard).vehicleHost==cars.at(0).host,
              "Independent player and AI boarding");
        Input low;
        low.drive.range=true;
        test->step(low);
        check(cars.at(1).low && !cars.at(0).low,"Cross-vehicle control leak");
    }
    {
        auto& gear=library.missions.at("copy.gear");
        gear.install();
        Inventory kit(gear.casualty);
        int wrap=kit.first(contentsOf(kit.first(Store::jacket)));
        for(int i=0;i<kit.count();++i) if(kit.kind(i)==Item::generic && kit.treatments(i)) wrap=i;
        check(kit.treatments(wrap)==((1u<<unsigned(Item::dressing))|(1u<<unsigned(Item::pressure))) &&
              kit.consume(wrap,kit.where(wrap)),"Data-only medical item");
        check(kit.recoil(kit.primary(),false)==.65f,"Data-only muzzle attachment");
    }
    {
        auto& m=library.missions.at("copy.group");
        m.install();
        auto scene=std::make_unique<Scene>(m.layout,false);
        m.prepare(*scene);
        auto test=std::make_unique<Benchmark>(*scene);
        auto& group=test->state.actors;
        for(int i=0;i<2;++i) {
            test->step();
            check(group.size()==4 && group.get(77).feet().x==8,"Missing mod guard");
            check(group.get(77).host!=group.get(2).host && group.get(77).kit.rifle>=0 &&
                  group.get(77).kit.rifle!=group.get(2).kit.rifle,"Shared guard inventory");
            test->step({reset});
        }
    }
    {
        auto& m=library.missions.at("copy.orders");
        m.install();
        auto scene=std::make_unique<Scene>(m.layout,false);
        m.prepare(*scene);
        auto test=std::make_unique<Benchmark>(*scene);
        test->step();
        check(!test->state.actors.active && test->state.actors.frozen,"Missing initial orders");
        test->step();
        check(test->state.actors.active && !test->state.actors.frozen,"Missing resume orders");
        test->step({reset});
        test->step();
        check(!test->state.actors.active && test->state.actors.frozen,"Reset did not replay orders");
    }
    {
        auto& m=library.missions.at("copy.solo");
        m.install();
        auto scene=std::make_unique<Scene>(m.layout,false);
        m.prepare(*scene);
        auto test=std::make_unique<Benchmark>(*scene);
        for(int i=0;i<10;++i) test->step();
        check(test->state.actors.size()==0 && test->state.inventory.count()==1 &&
              !test->state.inventory.hasRifle(),"Minimal kit created hidden range fixtures");
    }
    auto stock=drive(library.missions.at("core.island"));
    check(stock==drive(library.missions.at("copy.mission")),"Package origin changed trajectory");
    // Optional paired runs alternate order to reduce warm-up bias.
    if(std::getenv("TOP_COMPARE_CONTENT")) for(int pass=0;pass<4;++pass) {
        for(int i=0;i<2;++i) {
            auto id=(i+pass)%2 ? "core.island" : "copy.mission";
            check(stock==drive(library.missions.at(id)),"Repeated run diverged");
        }
    }
    auto modified=drive(library.missions.at("copy.cold"));
    check(std::get<1>(modified)>89 && std::get<2>(modified)!=std::get<2>(stock),"Engine override did not apply");
    std::cout<<"PASS shared packaged Koivu crew, drive, fuel and thermal state\n";
}
