// Public-package integration, privacy, physical cover, timed reports and
// reproducible CPU trials. Run from the repo root with the range test libraries.
#include "../src/range/content.hpp"
#include "../src/engine/persistence/state.hpp"
#include "../src/game/ai/inspector.hpp"
#include <iostream>
#include <chrono>
#include <cassert>
using namespace top::range;
using namespace top::range::ai;
namespace fs=std::filesystem;
static Sample person(int id,float x,float z,int team){
    Sample s;
    s.key=id;s.team=s.group=team;s.radio=true;
    s.eye={x,40,z};s.chest={x,39.7f,z};s.axis={0,0,-1};
    s.leg={x,39,z};s.arm={x+.25f,39.7f,z};return s;
}
int main(){
    {
        data::Library demo("assets/package.json","assets/maps/sandbox/package.json",false,{},"sandbox.awareness");
        auto& test=demo.missions.at("sandbox.awareness");
        test.install();
        Scene map(test.layout,false);test.prepare(map);
        auto run=std::make_unique<RangeState>(nullptr,map.world.casualty);
        run->initialise(map.world);
        assert(assets().perception.inspect && run->actors.size()>=2);
        for(int t=0;t<100;++t)assert(run->tick(map.world,map.collision,{}));
        assert(!run->senses.data.minds.empty());
        assert(run->senses.find(run->senses.data.minds.at(1),Store::player));
    }
    auto dir=fs::temp_directory_path()/("top-ai-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(dir);
    struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{dir};
    std::ofstream(dir/"package.json")<<R"({
        "id":"probe","version":"1","requires":{"core":"1"},"definitions":{
          "eyes":{"preset":"core.eyes","range_m":140,"curve":"0 0.35 1"},
          "watch":{"preset":"core.human_senses","vision":"probe.eyes"},
          "test":{"preset":"core.grid","perception.actor.2":"probe.watch","script_perception":true,"inspect_perception":true}
        }})";
    data::Library lib("assets/package.json",dir,false,{},"probe.test");
    auto& mission=lib.missions.at("probe.test");
    mission.install();
    Scene scene(mission.layout,false);mission.prepare(scene);
    auto& world=scene.world;
    auto plan=assets().perception;
    assert(plan.enabled && plan.presets[plan.assignment[1]].range==140);
    auto& p=plan.presets[0];
    Queries q{world,scene.collision};
    Contacts log;
    OpticalScene medium{&log.air};
    Perception ai;
    ai.begin(plan,1,2);
    ai.subjects={person(1,0,0,1),person(2,2,0,1),person(3,0,-20,2)};
    ai.index(world);
    auto& enemy=ai.subjects.back();
    auto view=medium.from(ai.subjects.front().eye);
    float clear=ai.vision(0,enemy,p,q,view,1,1);
    assert(clear>.8f && ai.vision(0,enemy,p,q,view,.05f,1)<clear);
    PhysicalObject door;door.center={0,40,-10};door.half={2,3,.2f};
    q.objects=ObjectView(&door,1);
    assert(ai.vision(0,enemy,p,q,view,1,1)==0);
    door.center.x=8;
    assert(ai.vision(0,enemy,p,q,view,1,1)==clear);
    {
        // A fresh contact must lose the right to fire behind new cover.
        // Gestures use the receiver's eye. Voice and radio remain available.
        auto config=assets();
        auto& mist=config.volume;
        mist=data::compileVolume(lib.catalog.records.at("core.layered_weather"));
        mist.coverage=0;mist.mistLevel=40;mist.mistExtinction=.23f;mist.mistHeight=5;
        BindingScope scope(mission.resolve(0,&config));
        auto observer=ai.subjects.front();
        auto fog=medium.from(observer.eye);
        assert(ai.vision(0,enemy,p,q,fog,1,1)==0);
        assert(!clearShot(q,medium,observer.eye,enemy.eye,observer.key,enemy.key));
        auto other=enemy;
        other.group=observer.group;other.team=observer.team;
        auto policy=p;
        policy.voice=policy.gesture=policy.radio=30;
        assert(ai.channel(other,observer,policy,q,medium)==Source::radio);
        other.radio=false;
        assert(ai.channel(other,observer,policy,q,medium)==Source::voice);
        observer.eye.y=other.eye.y=70;
        assert(ai.channel(other,observer,policy,q,medium)==Source::gesture);
        assert(clearShot(q,medium,observer.eye,other.eye,observer.key,other.key));
    }
    ai.hear(0,{enemy.eye,Cue::shot,3,1},p,q,0);
    auto& m=ai.data.minds[0];
    assert(m.contacts.size()==1 && !m.contacts[0].key && m.contacts[0].cue==int(Cue::shot) && m.contacts[0].position!=enemy.eye);
    for(int n=0;n<10;++n){ai.data.now+=20;ai.recognise(0,enemy,p,clear,.2f);}
    auto memory=*ai.find(m,3);
    assert(memory.stage==4 && memory.team==2);
    enemy.chest.x=700;
    auto old=Knowledge::aged(memory,p,ai.data.now+100);
    assert(old.position==memory.position && old.belief<memory.belief && old.radius>memory.radius);
    m.lastScan=ai.data.now;ai.communicate(plan,q,medium);
    assert(ai.data.reports.size()==1);
    ai.subjects[1].radio=false;
    ai.data.now+=p.delay;ai.communicate(plan,q,medium);
    assert(!ai.find(ai.data.minds[1],3));
    ai.subjects[1].radio=true;
    ai.recognise(0,enemy,p,clear,.2f);m.lastScan=ai.data.now;
    ai.communicate(plan,q,medium);auto seen=ai.data.now;
    ai.data.now+=p.delay;ai.communicate(plan,q,medium);
    auto report=ai.find(ai.data.minds[1],3);
    assert(report && report->seen==seen && report->source==Source::radio);
    ai.inspect=0;Inspector inspector;inspector.show(ai,plan);assert(inspector.revision);
    enemy.chest.x=0;
    ai.vision(0,enemy,p,q,view,1,1);
    MissionProgram program;
    program.name="probe";program.source=R"(mission.onStart(()=>{
        if(!mission.contacts(1).length || !mission.stimuli(1).some(s=>s.signal>0 && s.light===1))throw Error("No observations");
        mission.selectPerception(1,"probe.watch");
    });)";
    MissionInput input{};input.senses=&ai.data;
    MissionScript script;script.advance(program,input);assert(m.policy==1);
    auto state=[&]{
        auto s=std::make_unique<RangeState>(nullptr,world.casualty);s->initialise(world);return s;
    };
    auto live=state();auto restored=state();
    for(int n=0;n<120;++n)assert(live->tick(world,scene.collision,{}));
    assert(!live->senses.data.minds.empty());
    Bytes bytes;StateArchive{bytes,false}.state(*live,world);StateArchive{bytes,true}.state(*restored,world);
    for(int n=0;n<20;++n){
        live->tick(world,scene.collision,{});restored->tick(world,scene.collision,{});
        assert(live->senses==restored->senses);
    }
    std::cout<<"PASS mod overrides, visibility, hearing, stale contacts, radio, inspection, JS and restore\n";
    plan.script=false;
    for(int count:{1,10,50,100,200,500,1000}){
        Perception probe;
        plan.assignment.assign(count,0);
        std::vector<double> times;
        unsigned long long rays=0,delayed=0;int spotted=-1;
        for(int t=1;t<=300;++t){
            auto start=std::chrono::steady_clock::now();
            probe.begin(plan,t,count);
            for(int j=0;j<count;++j){
                auto s=person(-(j+1),(j%32)*9.f,(j/32)*9.f,1+j%2);
                if(!j)s.axis={1,0,0};
                s.group=j/8;
                probe.subjects.push_back(s);
            }
            probe.index(world);
            for(int i=0;i<count;++i)probe.scan(i,p,q,medium.from(probe.subjects[i].eye),1,1);
            probe.communicate(plan,q,medium);
            if(spotted<0)if(auto c=probe.find(probe.data.minds.front(),-2);c && c->stage>=2)spotted=t;
            auto us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
            if(t>100){times.push_back(us);rays+=probe.cost.rays;delayed+=probe.cost.deferred;}
        }
        if(count>1)assert(spotted>0 && spotted<=100);
        std::sort(times.begin(),times.end());
        std::cout<<count<<" p50_us="<<times[99]<<" p95_us="<<times[189]<<" p99_us="<<times[197]<<" detection_ticks="<<spotted<<" rays/tick="<<rays/200<<" deferred/tick="<<delayed/200<<std::endl;
    }
}
