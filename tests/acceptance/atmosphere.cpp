// Headless acceptance and isolated cost probe. The catalogue, QuickJS,
// sensors and replication use production paths without requiring a GPU.
#include "../../src/range/content.hpp"
#include "../../src/range/replication.hpp"
#include "../../src/range/fire_view.hpp"
#include "../../src/range/smoke.hpp"
#include "../../src/engine/persistence/state.hpp"
#include <iostream>
#include <chrono>
using namespace top::range;
static void check(bool ok,const char* text) {if(!ok) throw std::runtime_error(text);}
int main() try {
    data::Library library("assets/package.json",{},false);
    library.missions.at("core.grid").install();
    auto r=assets().emitters.air;
    check(r.enabled,"Disabled core provider");
    AirState air;
    Vec origin{0,2,0};
    for(float x:{0.f,200.f,500.f}) check(air.emit({x,2,0},Medium::smoke,r),"Release");
    auto& first=air.clouds.front();
    float expected=std::exp(-first.extinction*first.radius.x*4/3);
    for(float x:{0.f,200.f,500.f}) {
        Vec a{x-1,2,0},b{x+1,2,0};
        check(std::abs(air.transmission(a,b,1)-expected)<.0001f,"Separated plume optical depth");
        check(air.transmission(a,b,r.infrared)>expected,"Infrared attenuation");
    }
    check(std::abs(air.transmission(origin,{1,2,0},1)-std::sqrt(expected))<.0001f,"Inside plume");
    check(air.transmission({-1,4,0},{1,4,0},1)==1,"Clear ray");
    air.emit(origin,Medium::smoke,r);
    check(std::abs(air.transmission({-1,2,0},{1,2,0},1)-expected*expected)<.0001f,"Overlapping density");
    World w{flatTerrain};
    Sight empty;
    PhysicalObject panel{{.8f,2,0},{.05f,2,3}};
    r.media[0].wind=r.media[0].rise=0;
    for(int i=0;i<20;++i) transport(air,Queries{w,empty,{},ObjectView(&panel,1)},r);
    auto edge=[&]{auto& c=air.clouds.front();return c.p.x+c.radius.x;};
    check(edge()<=.75f,"Closed door");
    for(int i=0;i<20;++i) transport(air,Queries{w,empty},r);
    check(edge()>.75f,"Opened door");
    check(ignite(air,origin,r) && !ignite(air,origin,r),"Duplicate fire");
    MissionScript script;
    MissionProgram p;
    p.name="environment";
    p.source=R"(mission.onStart(()=>{
        if(!(mission.smokeDensity(0,2,0)>0 && mission.heatAt(0,2,0)>0 &&
             mission.transmission(-1,2,0,1,2,0)<1)) throw Error("missing atmosphere");
        mission.emitSmoke(1,2,3,"dust");
        mission.ignite(1,0,5);
        mission.extinguish(1,0,5);
    }))";
    script.advance(p,{0,0,0,0,0,0,nullptr,&air});
    check(script.pendingAir.size()==3 && script.pendingAir[0].action==1,"Mission command queue");
    {
        // Each medium alone still permits sight. The combined column must
        // close it, including for a mission restored into a moving front.
        auto config=assets();
        config.volume=data::compileVolume(library.catalog.records.at("core.layered_weather"));
        config.volume.coverage=0;
        config.volume.mistExtinction=.1f;
        config.stormVisibility=200;
        auto climate=std::make_shared<WeatherLayout>();
        climate->half=100;climate->clock.rate=1;
        climate->fronts.push_back({0,0,0,0,100,0,0,0,1});
        Weather weather;
        weather.begin(climate);
        AirState screen;
        check(screen.emit({10,0,0},Medium::smoke,r),"Plume under fog");
        MissionProgram test;
        test.name="visibility";
        test.source=R"(mission.onStart(s=>{
            for(const [sensor,expected] of [["visible",s.x],["infrared",s.y],["laser",s.z]]) {
                const actual=mission.transmission(0,0,0,20,0,0,sensor);
                if(Math.abs(actual-expected)>1e-5) throw Error("Mismatched "+sensor);
            }
            if(!s.score) {
                let rejected=false;
                try { mission.emitSmoke(0,0,0); } catch(e) { rejected=true; }
                if(!rejected) throw Error("Disabled smoke source");
            }
        }))";
        for(bool local:{false,true}){
            config.emitters.air.enabled=local;
            BindingScope scope(library.missions.at("core.grid").resolve(0,&config));
            MissionInput in{};
            in.air=&screen;in.weather=&weather;in.environmentTick=100;in.score=local;
            float depth=20*(.1f+3.912f/200)+(local?-std::log(expected):0);
            in.x=std::exp(-depth*r.visible);in.y=std::exp(-depth*r.infrared);in.z=std::exp(-depth*r.laser);
            check((in.x<r.cutoff)==local && in.y>r.cutoff,"Combined optical cutoff");
            MissionScript probe;
            probe.advance(test,in);
        }
    }
    lan::Audience audience;
    audience.clouds={0};audience.fires={0};
    lan::Packet packet;
    packet.atmosphere(air,&audience);
    AirState remote;
    lan::Packet received(packet.words.data(),int(packet.words.size()*4));
    received.atmosphere(remote,nullptr);
    received.finish();
    check(remote.clouds.size()==1 && remote.fires.size()==1 && remote.fires[0].fuel==1,"Disclosure");
    check(remote.clouds[0].extinction>=air.clouds[0].extinction-.0001f,"Network density");
    Bytes bytes;
    StateArchive out{bytes,false};
    out.list(air.clouds,AirState::limit);out.list(air.fires,AirState::fireLimit);
    AirState loaded;
    StateArchive in{bytes,true};
    in.list(loaded.clouds,AirState::limit);in.list(loaded.fires,AirState::fireLimit);
    check(loaded==air,"Checkpoint transport");
    suppress(loaded,origin,2);
    check(!loaded.fires[0].fuel,"Suppression");
    Contacts log;
    log.air=loaded;
    Soil soil;
    VehiclePhysics fleet;
    for(int t=10;t<=10000;t+=10) {
        log.tick=t;
        environment(log,Queries{w,empty},fleet,soil);
    }
    check(log.air.clouds.empty() && log.air.fires.empty(),"Retirement");
    auto climate=std::make_shared<WeatherLayout>();
    climate->side=1;climate->half=10;climate->regions.resize(1);
    climate->initialSnow=30;
    soil.area.columns=soil.area.rows=1;
    soil.area.surfaces={SurfaceType::grass};
    soil.weather.begin(climate);
    Vec centre{4,.1f,4};
    thaw(soil,Burn{centre,1,1},r);
    soil.commit();
    check(soil.sample(centre).snow==4 && soil.sample(centre).depth==0 && soil.revision,"Local thaw");
    check(soil.sample({5,0,5}).snow==0,"Thaw escaped heat footprint");
    auto advanceFire=[&]{
        log.reset();
        check(ignite(log.air,centre,r),"Initial ignition");
        for(int i=10;i<=500;i+=10) {
            log.tick=i;
            environment(log,Queries{w,empty},fleet,soil);
            soil.commit();
        }
    };
    advanceFire();
    check(log.air.fires.size()==1,"Spread through snow");
    soil.weather.cells[0].snow=0;
    soil.weather.cells[0].soil=0;
    advanceFire();
    check(log.air.fires.size()==5,"Local spread must stop after one generation");
    for(int i=510;i<=4000;i+=10) {
        log.tick=i;
        environment(log,Queries{w,empty},fleet,soil);
    }
    check(log.air.fires.empty() && log.air.scars.size()==5 && !ignite(log.air,centre,r),"Spent fuel");
    for(int n:{0,2,32,128,256}) {
        log.air={};
        for(int i=0;i<n;++i) log.air.emit({float(i%8),2,float(i/8)},Medium::smoke,r);
        if(n==256) check(!log.air.emit({100,2,0},Medium::dust,r) && log.air.rejected==1,"Capacity");
        EffectFrame fx;
        SmokeGrid grid;
        std::vector<double> costs;
        for(int j=0;j<300;++j) {
            auto state=log.air;
            auto start=std::chrono::steady_clock::now();
            transport(state,Queries{w,empty},r);
            auto view=log.view();view.air=&state;
            fx.particles.clear();
            drawAir(fx,view,{},{},nullptr,{});
            grid.build(fx.particles);
            costs.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
        }
        std::sort(costs.begin(),costs.end());
        std::cout<<n<<" volumes, "<<grid.cells.size()*sizeof(ParticleSprite)<<" bytes, median/p95/p99 us "
                 <<costs[150]<<' '<<costs[285]<<' '<<costs[297]<<'\n';
    }
    std::cout<<"PASS sparse volumes, transmission, openings, scripting, permissions, checkpoint, sleep\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
