// Public mission integration, door control, route validation and replay.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include <iostream>
#include <chrono>
#include <cassert>
using namespace top::range;
int main(int argc,char** argv){
    data::Library lib("assets/package.json","assets/maps/sandbox/package.json",false,{},"sandbox.navigation");
    auto& mission=lib.missions.at("sandbox.navigation");
    mission.install();
    Scene map(mission.layout,false);mission.prepare(map,true);
    mission.prepare(map);auto& w=map.world;
    assert(w.navigation && !w.navigation->pages.empty() && w.navigation->hits==w.navigation->pages.size());
    assert(!w.navigation->rooms.empty() && !w.navigation->entrances.empty());
    std::istringstream malformed("2 6399 2 1 0");
    std::vector<nav::Sample> spans;
    assert(!nav::readPage(malformed,spans));
    auto& settings=assets().perception.navigation;
    assert(settings.enabled() && settings.profiles.at(1).vehicle);
    auto start=[&]{
        auto state=std::make_unique<RangeState>(nullptr,w.casualty);
        state->initialise(w);return state;
    };
    auto a=start(),copy=start();
    auto& p=settings.profiles[0];
    assert(a->navigation.loaded);
    auto walk=[](const World& world,const nav::Settings& cfg,const nav::Profile& profile,
                 Vec from,Vec goal,int ticks,bool upstairs){
        CharacterMotion walker;walker.feet=from;
        nav::Cache cache;
        std::vector<nav::Route> routes(1);
        auto& r=routes.front();
        double bakePeak=0,queryPeak=0;
        std::vector<double> queries;
        queries.reserve(ticks);
        for(int t=0;t<ticks;++t){
            auto before=std::chrono::steady_clock::now();
            auto built=cache.built;
            cache.begin(cfg,routes,t);
            Input input{};
            nav::follow(cache,world,profile,r,walker,goal,input,t,routes,0,upstairs);
            if(r.status==nav::Status::blocked && r.next==t+profile.retry)
                std::cout<<"blocked "<<walker.feet.x<<" "<<walker.feet.z<<" nodes "<<r.nodes<<" at "<<t<<std::endl;
            queries.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-before).count());
            auto& peak=built==cache.built?queryPeak:bakePeak;
            peak=std::max(peak,queries.back());
            walker.movementKeys(input);
            assert(world.tick(walker,input));
            if(r.status==nav::Status::failed || r.status==nav::Status::reached)break;
        }
        std::sort(queries.begin(),queries.end());
        std::cout<<"navigation us p95 "<<queries[queries.size()*95/100]<<" max "<<queries.back()<<" bake peak "<<bakePeak<<" other peak "<<queryPeak<<std::endl;
        std::cout<<"walk "<<nav::names[int(r.status)]<<" at "<<walker.feet.x<<" "<<walker.feet.y<<" "<<walker.feet.z
                 <<" repairs "<<r.repairs<<" bakes "<<cache.built<<std::endl;
        return r.status==nav::Status::reached;
    };
    assert(walk(w,settings,p,{-16,0,6},{-16,2.52f,-5},2000,true));
    nav::Route high;high.elevated=true;
    assert(a->navigation.plan(w,{-16,0,6},{-16,2.52f,-5},p,high,0));
    assert(std::abs(high.corners.back().y-2.52f)<.01f);
    nav::Route low;
    assert(a->navigation.plan(w,{-19,0,-5},{-14,0,-5},p,low,0));
    assert(low.corners.back().y==0);
    assert(!a->navigation.plan(w,{-16,0,-5},{-16,2.52f,-5},p,high,0) || high.corners.size()>1);
    nav::Route probe;
    assert(a->navigation.plan(w,{0,0,4},{0,0,-9},p,probe,0));
    assert(probe.nodes>0 && probe.corners.size()>1);
    Vec last{0,0,4};
    for(auto pt:probe.corners){
        float cost;
        assert(nav::straight(w,last,pt,p,cost));
        last=pt;
    }
    auto time=[&](bool cold){
        std::vector<double> us;
        for(int i=0;i<100;++i){
            if(cold)a->navigation.tiles.clear();
            auto before=std::chrono::steady_clock::now();
            assert(a->navigation.plan(w,{0,0,4},{0,0,-9},p,probe,i));
            us.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-before).count());
        }
        std::sort(us.begin(),us.end());
        std::cout<<(cold?"cold":"cached")<<" us p50 "<<us[49]<<" p95 "<<us[94]<<" p99 "<<us[98]<<std::endl;
    };
    time(true);time(false);
    World blocked=w;
    auto gate=w.initial;
    blocked.dynamic=gate;
    float cost;
    assert(nav::straight(blocked,{11,0,4},{11,0,12},p,cost));
    gate.at(0).locked=true;
    assert(!nav::straight(blocked,{11,0,4},{11,0,12},p,cost));
    auto first=a->navigation.get(blocked,{11,0,4},p,1);
    gate.at(0).locked=false;
    assert(first!=a->navigation.get(blocked,{11,0,4},p,2));
    // A moved obstacle outside the page must not evict a valid door path.
    auto unlocked=a->navigation.get(blocked,{11,0,4},p,3);
    PhysicalObject box;box.center={80,1,80};box.half={.5f,1,.5f};
    gate.push_back(box);blocked.dynamic=gate;
    assert(unlocked==a->navigation.get(blocked,{11,0,4},p,4));
    gate.back().center={11,1,6};
    assert(unlocked!=a->navigation.get(blocked,{11,0,4},p,5));
    assert(!nav::straight(blocked,{11,0,4},{11,0,12},p,cost));
    gate.pop_back();blocked.dynamic=gate;
    {
        auto rule=settings;
        rule.quota=rule.searches=1;
        nav::Cache cache;
        std::vector<nav::Route> requests(5);
        for(auto& r:requests){r.requested=r.submitted=r.active=50;r.status=nav::Status::queued;}
        requests[0].requested=0;requests[1].priority=3;
        requests[2].complex=requests[3].complex=true;requests[3].priority=2;
        requests[4].submitted=40;
        cache.begin(rule,requests,51);
        assert(cache.grants[0] && !cache.grants[1] && !cache.grants[2] && cache.grants[3] && !cache.grants[4]);
        requests.resize(2);
        requests[0].last={11,0,7};requests[0].portal=0;requests[0].reserved=55;
        auto& r=requests[1];
        r.status=nav::Status::moving;r.goal={11,0,12};r.corners={r.goal};
        r.last={11,0,6};r.progress=50;r.checked=80;
        CharacterMotion m;m.feet=r.last;
        Input cmd{};
        cache.begin(rule,requests,51);
        nav::follow(cache,blocked,p,r,m,r.goal,cmd,51,requests,1);
        assert(r.status==nav::Status::waiting);
        for(int t=52;t<62;++t){
            cache.begin(rule,requests,t);
            nav::follow(cache,blocked,p,r,m,r.goal,cmd,t,requests,1);
        }
        cache.begin(rule,requests,62);
        nav::follow(cache,blocked,p,r,m,r.goal,cmd,62,requests,1);
        assert(r.status!=nav::Status::waiting && r.portal==0);
    }
    Vec screen;
    assert(nav::cover(w,settings,p,{0,0,4},{0,1,-9},screen,{},0,0));
    bool around=false,entered=false,opened=false,up=false,down=false;
    auto step=[&](auto& state){assert(state.tick(w,map.collision,{}));};
    for(int t=0;t<2200;++t){
        step(*a);
        if(t==70)for(int i:{0,1}){
            auto guard=a->actors.motion(a->actors.at(i).host);
            assert(guard.lowReady && guard.lowered>.99f);
        }
        if(t==0 || t==150){
            if(!t)assert(a->senses.data.routes[0].status==nav::Status::queued);
            Bytes save;StateArchive{save,false}.state(*a,w);StateArchive{save,true}.state(*copy,w);
        }else{
            step(*copy);
            assert(a->senses.data.routes==copy->senses.data.routes);
        }
        auto guard=a->actors.at(0).feet(),second=a->actors.at(1).feet();
        around|=guard.z<-8.4f;entered|=second.z>11.4f;
        auto walker=a->actors.at(2).feet();
        up|=walker.y>2.5f && walker.z<-4.5f;
        down|=up && walker.z>5.5f && walker.y<.1f;
        opened|=a->objects.at(0).yaw>1;
    }
    std::cout<<"wall/entry/door/ascent/descent "<<around<<entered<<opened<<up<<down<<std::endl;
    assert(around && entered && opened && up && down);
    MissionProgram program;program.name="navigation";
    program.source=R"(mission.onStart(()=>{
        if(!mission.navigationRooms(1).length || !mission.navigationEntrances(1).length)throw Error("Missing topology");
        if(!mission.navigation(1).status)throw Error("No route");
        mission.replan(1);
    });)";
    MissionScript js;js.advance(program,a->scriptInput());
    assert(a->senses.data.routes.at(0).status==nav::Status::idle);
    // Exercise the real request queue, local clearance, steering and group
    // index on stationary inputs. Excludes movement, physics and perception.
    for(int n:{30,100,200,500,1000}){
        auto data=mission.paths;
        auto& plan=data.perception;
        plan.teams.assign(n,1);plan.groups.resize(n);
        for(int i=0;i<n;++i)plan.groups[i]=i/5;
        BindingScope bind(mission.resolve(0,&data));
        nav::Cache cache;
        std::vector<nav::Route> batch(n);
        std::vector<CharacterMotion> actors(n);
        for(int i=0;i<n;++i)actors[i].feet={float(20+i%25*2),0,float(20+i/25*2)};
        std::vector<double> times;
        times.reserve(180);
        std::vector<int> waits;
        for(int t=0;t<180;++t){
            auto before=std::chrono::steady_clock::now();
            cache.begin(settings,batch,t);
            for(int i=0;i<n;++i){
                auto& r=batch[i];
                Input cmd{};
                nav::follow(cache,w,p,r,actors[i],actors[i].feet+Vec{0,0,3},cmd,t,batch,i);
                if(r.revision==1 && r.status==nav::Status::moving && r.checked==t+10 && r.progress==t)
                    waits.push_back(t);
            }
            times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-before).count());
            assert(cache.completed<=unsigned(t*settings.quota));
        }
        assert(waits.size()==size_t(n));
        std::sort(times.begin(),times.end());
        std::cout<<"steering "<<n<<" p50/p95/p99 us "<<times[89]<<"/"<<times[170]<<"/"<<times[178]
                 <<" initial requests p95 ms "<<waits[(n*95-1)/100]*10<<std::endl;
    }
    auto profiles=settings.profiles;
    // Pass a Mods directory containing the compiled Bothnia package to
    // exercise the release survey. Normal CI also works from a clean clone.
    const char* id=argc>1?"bothnia.explore":"core.island";
    data::Library stock("assets/package.json",argc>1?argv[1]:"",false,{},id);
    auto& island=stock.missions.at(id);
    island.install();
    Scene land(island.layout,false);
    island.prepare(land);
    Soil soil;
    soil.start(land.world.soilArea);
    if(soil.area.enabled())land.world.terrain.soil=&soil;
    if(soil.regional()){
        auto& profile=profiles.front();
        auto origin=nav::originFor({0,0,-166},profile);
        std::vector<nav::Sample> before,selective,reference;
        nav::extract(land.world,origin,profile,before);
        auto [k,i]=soil.address({0,0,-166});
        soil.mark(k,i%Soil::side,i/Soil::side);soil.publish();
        nav::extract(land.world,origin,profile,selective,&before,0);
        nav::extract(land.world,origin,profile,reference);
        assert(selective==reference);
    }
    for(auto& profile:profiles){
        nav::Regional regional;
        Vec via;
        int visited=0;
        assert(regional.next(land.world,{0,0,-166},{2000,0,-166},profile,via,visited));
        nav::Cache squad;
        nav::Route a1,a2;
        auto start=nav::ground(land.world,{0,0,-166});
        squad.plan(land.world,start,{2000,0,-166},profile,a1,0,3,1);
        squad.plan(land.world,start,{2000,0,-166},profile,a2,0,3,1);
        assert(squad.sharedRoutes==1 && a1.via==a2.via);
        std::cout<<id<<" "<<profile.id<<" expanded "<<visited<<std::endl;
    }
    if(argc>1){
        auto data=island.paths;
        data.perception.teams.assign(1,1);data.perception.groups.assign(1,1);
        BindingScope bind(island.resolve(0,&data));
        assert(walk(land.world,settings,profiles.front(),nav::ground(land.world,{0,0,-166}),{2000,0,-166},240000,false));
    }
    std::cout<<"PASS navigation"<<std::endl;
}
