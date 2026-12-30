// Campaign regression for the packaged authority. Use disposable slots to
// compare live and restored ticks, damage recovery, timers and independent forks.
#include "../../src/range/content.hpp"
#include "../../src/range/free_camera.hpp"
#include "../../src/engine/persistence/campaign.hpp"
using namespace top::range;
namespace fs=std::filesystem;
static void check(bool pass,const char* what){if(!pass) throw std::runtime_error(what);}
static void rejected(auto action,std::string_view reason) {
    try {action();} catch(const std::runtime_error& e) {
        if(std::string_view(e.what()).find(reason)!=std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Incompatible campaign accepted");
}
static void generations(const fs::path& root) {
    CampaignStore store(root/"generations");
    CampaignImage image;
    image.actors={1};
    image.terrain={2};
    std::string base="M08.4/trial.drive/core.grid_world/1/solo";
    std::string deps="/core@1#1/trial@1#2/js-3";
    auto lock=base+deps;
    store.write(image,"M08.3"+lock.substr(5));
    auto path=store.manifest(1);
    auto legacy=store.load(path,1024);
    rejected([&]{store.read(lock);},"Choose a fresh slot");
    check(store.load(path,1024)==legacy,"Rejected legacy save changed");

    // Deliberately mix intact generations. The newest wins in either file,
    // even when only the older one is compatible.
    store.write(image,lock);
    check(store.read(lock).serial==2,"Stale legacy generation blocked restore");
    auto reject=[&](const std::string& key,const char* reason) {
        rejected([&]{store.read(key);},reason);
    };
    reject("M08.4/other.drive/core.grid_world/1/solo"+deps,"mission changed");
    reject("M08.4/trial.drive/other.world/1/solo"+deps,"map changed");
    reject("M08.4/trial.drive/core.grid_world/2/solo"+deps,"map revision changed");
    reject("M08.4/trial.drive/core.grid_world/1/host"+deps,"host/solo");
    reject(base+"/aaa@1#4"+deps,"added dependency aaa");
    reject(base+"/trial@1#2/js-3","dropped dependency core");
    reject(base+"/core@1#1/trial@1#2","script changed");
    auto changed=base+"/core@2#4/trial@1#2/js-3";
    store.write(image,changed);
    reject(lock,"required package core changed");
    check(store.read(changed).serial==3,"Newest incompatible generation lost");
}
// Replay the real 41-tick fork with a different catalogue. Compare persistent
// state and resolved item keys because raw definition indices are local.
static auto restoreFork(data::Mission& m,const fs::path& root) {
    BindingScope selected(m.resolve());
    Scene scene(m.layout,false);
    m.prepare(scene);
    auto& w=scene.world;
    Campaign save(m.selectCampaign(w,"two",false),m.id,root);
    auto state=std::make_unique<RangeState>(nullptr,w.casualty);
    state->initialise(w);
    check(save.resume(*state,w)==41,"Fork progress lost");
    Bytes bytes;
    StateArchive{bytes,false}.state(*state,w);
    std::vector<std::string> items;
    auto& kit=state->inventory;
    for(int i=0;i<kit.count();++i) items.push_back(kit.record(i)->key);
    check(!items.empty(),"Missing fork inventory");
    return std::tuple{kit.definition(0),std::move(bytes),std::move(items)};
}
static void timers() {
    MissionProgram p;
    p.name="clock";
    p.campaign=true;
    p.source=R"JS(
        mission.handler("finish",(s,arg)=>mission.set("done",arg));
        mission.onStart(()=>{mission.set("n",mission.get("n",0)+1);mission.after(.03,"finish",7);});
        mission.onEnter(0,0,1,()=>mission.set("entry",mission.get("entry",0)+1));
    )JS";
    MissionScript a,b;
    a.advance(p,{0,0,0,0,0,0});
    b.snapshot=a.snapshot;
    for(int tick=1;tick<=4;++tick) {
        MissionInput in{double(tick),0,0,0,0,0};
        a.advance(p,in);b.advance(p,in);
        check(a==b,"Script discontinuity");
    }
    check(b.snapshot.find("\"done\":7")!=std::string::npos,"Lost timer");
    p.source="mission.after(.03,()=>{});";
    try {MissionScript{}.advance(p,{});} catch(const std::exception& e) {
        check(std::string(e.what()).find("named")!=std::string::npos,"Wrong timer rejection");
        return;
    }
    throw std::runtime_error("Anonymous timer accepted");
}
static bool same(const RangeState& a,const RangeState& b) {
    if(a==b) return true;
    if(a.participants!=b.participants) std::cerr<<"Changed participants\n";
    if(a.reservations!=b.reservations) std::cerr<<"Changed reservations\n";
    if(a.script!=b.script) std::cerr<<"Changed script\n";
    if(a.scriptReady!=b.scriptReady) std::cerr<<"Changed scriptReady\n";
    if(a.soil!=b.soil) std::cerr<<"Changed soil\n";
    if(a.vehicles!=b.vehicles) std::cerr<<"Changed vehicles\n";
    if(a.rescues!=b.rescues) std::cerr<<"Changed rescues\n";
    if(a.objects!=b.objects) std::cerr<<"Changed objects\n";
    if(a.player!=b.player) std::cerr<<"Changed player\n";
    if(a.weapon!=b.weapon) std::cerr<<"Changed weapon\n";
    if(a.inventory!=b.inventory) std::cerr<<"Changed inventory\n";
    if(a.lastTransfer!=b.lastTransfer) std::cerr<<"Changed lastTransfer\n";
    if(a.flight!=b.flight) std::cerr<<"Changed flight\n";
    if(a.actors!=b.actors) std::cerr<<"Changed actors\n";
    if(a.care!=b.care) std::cerr<<"Changed care\n";
    if(a.health!=b.health) std::cerr<<"Changed health\n";
    if(a.drillStep!=b.drillStep) std::cerr<<"Changed drillStep\n";
    if(a.score!=b.score) std::cerr<<"Changed score\n";
    if(a.contacts!=b.contacts) std::cerr<<"Changed contacts\n";
    if(a.nextOrder!=b.nextOrder) std::cerr<<"Changed nextOrder\n";
    return false;
}
static void run(data::Mission& m,const fs::path& root) {
    m.install();
    Scene scene(m.layout,false);
    m.prepare(scene);
    auto& w=scene.world;
    auto profile=m.selectCampaign(w,"one",false);
    auto make=[&] {
        auto s=std::make_unique<RangeState>(nullptr,w.casualty);
        s->initialise(w);
        return s;
    };
    auto a=make(),b=make();
    if(a->soil.regional() || a->soil.fineCount()>=17) {
        // The complete codec is the reference for dirty tile updates,
        // including removal of the last sample during an outstanding write.
        auto perf=profile;
        perf.slot="solo-history";
        Campaign save(perf,m.id,root);
        auto live=make();
        int snow=live->soil.weather.layout?10:0;
        for(int i=0;i<100000;++i) {
            int j=i%6000;
            if(live->soil.regional()) live->soil.record(i/80,i%80+81,{5,50,50,snow});
            else live->soil.record(i/6000,81+j%78+80*(j/78),{5,50,50,snow});
        }
        live->soil.publish();
        auto now=std::chrono::steady_clock::now;
        auto ms=[](auto d){return std::chrono::duration<double,std::milli>(d).count();};
        size_t firstSize=0;
        for(int pass=0;pass<4;++pass) {
            auto before=now();
            save.publish(*live,w,pass,true);
            auto capture=now();
            if(pass==0) {
                live->soil.record(0,81,{});
                live->soil.record(1,82,{30,50,50,snow});
                live->soil.publish();
            }
            save.finish();
            auto end=now();
            auto loaded=make();
            auto dir=root/("mission-"+m.id)/"slot-solo-history";
            size_t bytes=0;
            for(auto& e:fs::directory_iterator(dir)) if(e.is_regular_file()) bytes+=e.file_size();
            std::cout<<"History "<<pass<<" capture_ms "<<ms(capture-before)
                     <<" wait_ms "<<ms(end-capture)<<" bytes "<<bytes<<std::endl;
            if(!pass) firstSize=bytes;
            if(pass==1) check(bytes<firstSize+131072,"Excessive page churn");
            if(pass==3) {
                auto start=now();
                check(save.resume(*loaded,w)==pass && live->soil==loaded->soil,"Dirty tile restore");
                std::cout<<"History restore_ms "<<ms(now()-start)<<std::endl;
            }
        }
    }
    if(w.vehicles && !a->soil.regional()) {
        auto moving=make(),restored=make();
        auto& truck=moving->vehicles.truck;
        if(!moving->objects.empty()) {
            truck.cargo=0;
            moving->objects.front().secured=true;
        }
        truck.weigh({},50);
        FreeCamera camera;
        camera.toggle();
        camera.maximum=camera.speed=5000;
        Input flight;
        flight.keys=forward;
        DriveInput drive;
        drive.ignition=drive.parking=true;
        drive.throttle=1;
        auto advance=[&](RangeState& state) {
            auto live=w;
            live.terrain.soil=&state.soil;
            if(w.terrain.streamed) {
                auto& v=state.vehicles.truck;
                auto p=v.body.pose.o,f=v.body.pose.z;
                drive.steer=std::clamp(-2*(std::atan2(koivu::road(p.z+6)-p.x,6.f)-std::atan2(f.x,f.z)),-1.f,1.f);
                drive.throttle=v.speed()<6 ? 1.f : .25f;
            }
            state.vehicles.step(live,drive,{});
            state.soil.commit();
        };
        // Travel along the route. The spawn can straddle the X cell seam at rest.
        auto region=[](const Truck& v){auto p=v.body.pose.o;return top::regionAt(p.x,p.z).second;};
        auto start=region(truck);
        int n=0;
        while(region(truck)==start && n<1100) {
            camera.advance(moving->player,flight,.01f);
            advance(*moving);
            drive.ignition=drive.parking=false;
            ++n;
        }
        std::cout<<"Travel ticks "<<n<<" z "<<truck.body.pose.o.z<<" speed "<<truck.speed()<<std::endl;
        check(region(truck)!=start,"No regional crossing");
        check((!moving->soil.tiles.empty())==m.deformable && infantry::length(camera.view.feet)>1000,"Travel evidence");
        auto loaded=profile;
        loaded.slot="solo-drive";
        Campaign save(loaded,m.id,root);
        save.publish(*moving,w,n,true);
        save.finish();
        check(save.resume(*restored,w)==n && same(*moving,*restored),"Moving vehicle restore");
        for(int i=0;i<100;++i) {
            camera.advance(moving->player,flight,.01f);
            advance(*moving);
            advance(*restored);
            check(moving->vehicles==restored->vehicles,"Moving suspension drift");
            check(moving->soil==restored->soil,"Restored tracks diverged");
        }
    }
    auto tick=[&](RangeState& s,int i) {
        Input input;
        input.keys=i<30?unsigned(forward):0u;
        input.selectRifle=i==1;
        input.fire=i==40;
        check(s.tick(w,scene.collision,input),"Tick failed");
    };
    for(int i=0;i<41;++i) tick(*a,i);
    if(a->soil.regional()) {
        for(float x:{-.1f,0.f,.1f}) {
            auto [k,i]=a->soil.address({x,0,0});
            a->soil.record(k,i,{30,100,1,0});
        }
        a->soil.publish();
    }
    {
        Campaign save(profile,m.id,root);
        check(save.resume(*b,w)==0,"Unexpected progress");
        save.publish(*a,w,41,true);
        save.finish();
        check(save.resume(*b,w)==41,"Resume clock");
        check(same(*a,*b),"Initial restore mismatch");
        save.fork(m.id,"solo-two",*b,w,41,root);
        for(int i=41;i<100;++i) {
            tick(*a,i);tick(*b,i);
            check(same(*a,*b),"After resume mismatch");
        }
        save.publish(*a,w,100,true);
        tick(*a,100);
        save.finish();
    }
    auto dir=root/("mission-"+m.id)/"slot-solo-one";
    std::ofstream(dir/"pending")<<"incomplete";
    {
        Campaign save(profile,m.id,root);
        auto after=make();
        check(save.resume(*after,w)==100 && *after==*b,"Interrupted save or capture race");
    }
    fs::remove(dir/"pending");
    fs::create_directory(dir/"pending");
    {
        Campaign save(profile,m.id,root);
        auto after=make();
        check(save.resume(*after,w)==100,"Missing source");
        bool rejected=false;
        try {Campaign busy(profile,m.id,root);} catch(const std::runtime_error&) {rejected=true;}
        check(rejected,"Concurrent host admitted");
        rejected=false;
        try {
            save.publish(*after,w,100,true);
            save.finish();
        } catch(const std::runtime_error&) {rejected=true;}
        check(rejected,"Failed write ignored");
    }
    fs::remove(dir/"pending");
    {
        Campaign save(profile,m.id,root);
        auto after=make();
        check(save.resume(*after,w)==100 && *after==*b,"Failed write altered slot");
    }
    std::ofstream(dir/"even.save")<<"damaged";
    {
        Campaign save(profile,m.id,root);
        auto prior=make();
        check(save.resume(*prior,w)==41,"Previous generation lost");
        auto second=profile;
        second.slot="solo-two";
        Campaign copy(second,m.id,root);
        auto fork=make();
        check(copy.resume(*fork,w)==41 && *fork==*prior,"Fork changed");
    }
    profile.lock+="mismatch";
    try {Campaign invalid(profile,m.id,root);invalid.resume(*b,w);}
    catch(const std::exception& e) {
        check(std::string(e.what()).find("matching mission")!=std::string::npos,"Wrong mismatch");
        return;
    }
    throw std::runtime_error("Wrong package accepted");
}
int main(int argc,char** argv) try {
    timers();
    auto root=fs::temp_directory_path()/("m07-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root),"Test directory");
    generations(root);
    data::Library lib("assets/package.json","",false);
    run(lib.missions.at("core.grid"),root);
    run(lib.missions.at("core.island"),root);
    auto mod=root/"Mods"/"Trial";
    fs::create_directories(mod);
    std::ofstream(mod/"package.json")<<R"({"id":"trial","version":"1","requires":{"core":"1"},
        "definitions":{"drive":{"preset":"core.grid","provider.deformation":"physical","campaign_seconds":10}}})";
    data::Library mods("assets/package.json",(root/"Mods").string(),false);
    run(mods.missions.at("trial.drive"),root);
    auto [first,bytes,items]=restoreFork(mods.missions.at("trial.drive"),root);
    std::ofstream(root/"Mods/aaa.json")<<R"({"id":"aaa","version":"1",
        "definitions":{"tag":{"kind":"item","name":"Tag","grams":10,"volume_dl":1}}})";
    data::Library extra("assets/package.json",root/"Mods",false);
    check(extra.catalog.records.contains("aaa.tag"),"Unrelated package absent");
    auto [shifted,restored,keys]=restoreFork(extra.missions.at("trial.drive"),root);
    check(first!=shifted,"Unrelated item did not shift catalogue indices");
    check(bytes==restored && items==keys,"Unrelated mod changed campaign contents");
    std::ofstream(mod/"package.json")<<R"({"id":"trial","version":"1","requires":{"core":"1"},
        "definitions":{"drive":{"preset":"core.grid","provider.deformation":"physical","campaign_seconds":11}}})";
    data::Library changed("assets/package.json",root/"Mods",false);
    rejected([&]{restoreFork(changed.missions.at("trial.drive"),root);},"required package trial changed");
    check(std::tie(first,bytes,items)==restoreFork(mods.missions.at("trial.drive"),root),"Rejected mod edit changed campaign");
    if(argc==3) {
        data::Library regional("assets/package.json",argv[1],false,{},argv[2]);
        run(regional.missions.at(argv[2]),root);
    }
    fs::remove_all(root);
    std::cout<<"PASS campaign restore, timers, recovery and fork\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
