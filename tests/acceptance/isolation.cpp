// tests/build.py exercises the real package and session paths without a window.
// The mod fixture deliberately reuses core IDs so cross-world leaks are visible.
#include "../../src/range/session.hpp"
#include "../../src/range/content.hpp"
#include <iostream>
#include "../../src/peak_memory.hpp"
using namespace top::range;
using namespace std::chrono_literals;
using data::check;
template<class F> void rejected(F run,std::string_view reason) {
    try {run();} catch(const std::exception& e) {
        if(std::string_view(e.what()).find(reason)!=std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Accepted invalid candidate");
}
static auto scene(const data::Mission& m,bool preview=false) {
    BindingScope scope(m.resolve());
    auto result=std::make_unique<Scene>(m.layout,false);
    m.prepare(*result);
    result->world.preview=preview;
    return result;
}
static void timers() {
    MissionProgram p;
    p.name="isolation";
    p.source=R"js(mission.onStart(()=>{
        mission.after(.02,()=>mission.objective("first"));
        mission.after(.02,()=>mission.objective("second"));
        mission.every(.03,()=>mission.objective(String(mission.random("route",42))));
    }))js";
    MissionScript a,b;
    auto step=[&](MissionScript& s,int i){s.advance(p,{double(i),0,0,0,0,0});};
    for(int i=0;i<=3;++i) {
        step(a,i);
        if(i==1) check(a.objective.empty(),"Premature wake");
        if(i==2) check(a.objective=="second","Deadline order");
    }
    b.snapshot=a.snapshot;
    for(int i=0;i<=3;++i) step(b,i);
    check(a.objective!=b.objective,"Stream failed to advance");
    for(int i=4;i<=6;++i) step(a,i);
    check(a.snapshot==b.snapshot,"Stream restore or timer mismatch");
}
int main() try {
    namespace fs=std::filesystem;
    auto root=fs::temp_directory_path()/("top-isolation-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(root)) return 2;
    struct Cleanup { fs::path path; ~Cleanup(){std::error_code ec; fs::remove_all(path,ec);} } cleanup{root};
    fs::create_directory(root/"Mods");
    std::ofstream(root/"Mods/trial.json")<<R"({"id":"trial","version":"1","requires":{"core":"1"},"definitions":{
      "slow":{"preset":"core.rifle","interval_ticks":15},
      "kit":{"preset":"core.kit","item.rifle":"trial.slow"},
      "season":{"preset":"core.winter","calendar_year":2028,"calendar_month":2,"calendar_day":29},
      "shower":{"kind":"weather_front","x":0,"z":0,"vx":1,"vz":2,"radius_m":320,
         "mm_h":4,"cooling_c":3,"repeat_h":0,"start_h":1},
      "wet":{"preset":"core.grid","provider.weather":"trial.season","extend.weather.01":"trial.shower"},
      "dry":{"preset":"core.grid","provider.weather":"disabled"},
      "demo":{"preset":"core.grid","loadout":"trial.kit"}}})";
    data::Library lib("assets/package.json",root/"Mods",false);
    auto& first=lib.missions.at("core.grid");
    auto& second=lib.missions.at("trial.demo");
    first.install();
    Rifle original;
    second.install();
    Rifle changed;
    data::check(original.interval==12 && changed.interval==15,"Second mission changed first rifle");
    first.install();
    data::check(changed.interval==15,"Restoring first mission changed second rifle");
    auto& island=lib.missions.at("core.island");
    auto initial=installed;
    auto bad=island;
    ++bad.paths.surveyRevision;
    rejected([&]{bad.install();},"map changed");
    check(installed==initial,"Failed install displaced original");
    auto& wet=lib.missions.at("trial.wet");
    check(wet.climate.clock.year==2028 && wet.climate.fronts.size()==1 &&
          wet.climate.fronts.front().precip==4,"Selected provider and extension");
    auto& dry=lib.missions.at("trial.dry");
    check(!dry.climate.clock.year && dry.paths.wind.x==0,"Disabled weather");
    fs::create_directory(root/"Other");
    fs::copy_file(root/"Mods/trial.json",root/"Other/package.json");
    data::Library alternate("assets/package.json",root/"Other",false);
    check(*alternate.missions.at("trial.demo").lock==*second.lock,"Root-dependent resolution");
    std::ofstream(root/"Other/bad.json")<<R"({"id":"bad","version":"1","requires":{"core":"1"},"definitions":{
      "sky":{"kind":"environment","wind_x":3},"broken":{"preset":"core.grid","provider.weather":"bad.sky"}}})";
    rejected([&]{data::Library invalid("assets/package.json",root/"Other",false);},"wind_z");
    check(installed==initial,"Bad provider displaced live world");
    timers();

    auto primary=scene(first),preview=scene(second,true);
    auto a=std::make_unique<Simulation>(primary->world,primary->collision,Capture::diagnostic);
    auto b=std::make_unique<Simulation>(preview->world,preview->collision);
    check(a->weapon().interval==12 && b->weapon().interval==15,"Wrong session at construction");
    auto& actors=a->actors();
    auto target=actors.handle(1);
    check(!b->actors().identity(target),"Cross-world handle");
    auto gear=actors.resolve(top::componentKey(top::Domain::equipment,0)).value();
    top::Cursor cursor;
    top::EntityTarget page[1];
    auto allow=[](top::Handle){return true;};
    auto result=actors.query(cursor,page,1,allow);
    check(result.written==1 && result.more,"Missing first page");
    check(actors.query(cursor,page,2,allow).status==top::Admission::denied,"Grant revocation");
    check(actors.admit(page[0],{},false)==top::Admission::denied,"Unauthorised motion");
    top::Cursor filtered;
    auto onlySecond=[&](top::Handle h){return actors.identity(h)==2;};
    top::EntityTarget permitted[1];
    check(actors.query(filtered,permitted,3,onlySecond).written==1 &&
          actors.identity(permitted[0].handle)==2,"Private actor disclosed");
    auto old=a->ticket();
    Input restart{reset};
    check(a->pump(10ms,restart) && old!=a->ticket(),"Reset reused lifetime");
    check(!actors.identity(gear) && !actors.identity(target),"Stale entities");
    check(actors.query(cursor,page,1,allow).status==top::Admission::staleRevision,"Stale page");
    check(actors.admit(page[0],{},true)==top::Admission::staleTarget,"Stale motion");
    check(b->ticks()==0,"Unrelated session advanced");
    auto pool=std::make_unique<top::Batch>(2,128);
    auto serial=std::make_unique<Simulation>(preview->world,preview->collision,Capture::play,pool.get());
    for(int i=0;i<200;++i) {
        Input x{},y{};
        x.fire=i%15==0;
        y=x;
        check(a->pump(10ms,y) && b->pump(10ms,x),"Overlapping worlds");
    }
    for(int i=0;i<200;++i) {
        Input x{};
        x.fire=i%15==0;
        check(serial->pump(10ms,x),"Independent comparison");
    }
    check(serial->sameState(*b) && a->verify(),"Serial comparison or replay");
    serial.reset();
    pool.reset();
    std::weak_ptr<const Bindings> prior;
    using Clock=std::chrono::steady_clock;
    for(int cycle=0;cycle<3;++cycle) {
        auto start=Clock::now();
        auto map=scene(island);
        auto session=std::make_unique<Simulation>(map->world,map->collision);
        const auto ready=Clock::now();
        check(prior.expired(),"Previous map still pinned");
        prior=map->world.definitions();
        auto ticket=session->ticket();
        check(map->world.definitions()->survey->plan.revision==island.paths.surveyRevision,"Wrong survey");
        island::Workers workers;
        std::promise<void> release,started;
        auto wait=release.get_future().share();
        auto job=[&]{
            BindingScope bind(map->world.definitions());
            return workers.submit([&,ticket]{
                started.set_value();
                wait.wait_for(10s);
                return std::pair{ticket,island::activeMap().plan.revision};
            });
        }();
        started.get_future().wait();
        Input in{};
        auto ok=b->pump(10ms,in) && session->pump(10ms,in);
        session.reset();
        map.reset();
        auto pinned=!prior.expired();
        auto resume=Clock::now();
        release.set_value();
        auto [retired,revision]=job.get();
        const auto waitUs=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-resume).count();
        std::cout<<"restart="<<cycle<<" ready_ms="<<std::chrono::duration<double,std::milli>(ready-start).count()
                 <<" worker_resume_us="<<waitUs<<'\n';
        check(ok && pinned && !b->accepts(retired) && revision==island.paths.surveyRevision,"Stalled job isolation");
    }
    check(prior.expired() && installed==initial,"Session teardown");
    std::cout<<"PASS session isolation, replay, retirement and providers peak_bytes="<<top::peak_resident_bytes()<<'\n';
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
