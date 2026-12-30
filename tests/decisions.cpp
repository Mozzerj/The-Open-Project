// Authoritative combat, creator controls, checkpoint continuity and cost.
// Diagnostic timing excludes world, motion, sensing, scripting and ballistics.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include <iostream>
#include <cassert>
using namespace top::range;
using namespace top::range::ai;
int main(){
    {
        namespace fs=std::filesystem;
        auto dir=fs::temp_directory_path()/("ai10-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directory(dir);
        struct Clean{fs::path path;~Clean(){std::error_code ec;fs::remove_all(path,ec);}} cleanup{dir};
        std::ofstream(dir/"package.json")<<R"({"id":"other","version":"1","requires":{"core":"1"},"definitions":{
          "rule":{"preset":"core.infantry_decisions","weight.observe":2,"engagement":"never"},
          "example":{"preset":"core.grid","provider.decisions":"core.infantry_decisions","decisions.actor.2":"other.rule"}
        }})";
        data::Library other("assets/package.json",dir,false,{},"other.example");
        other.missions.at("other.example").install();
        auto& rules=assets().perception.decisions;
        assert(rules.profiles[rules.assignment[1]].engagement==Permission::never);
        assert(rules.profiles[rules.assignment[0]].engagement==Permission::identified);
    }
    data::Library lib("assets/package.json","assets/maps/sandbox/package.json",false,{},"sandbox.combat");
    auto& mission=lib.missions.at("sandbox.combat");
    mission.install();Scene map(mission.layout,false);mission.prepare(map);
    auto& w=map.world;
    auto& plan=assets().perception;
    auto b=plan.decisions.profiles.at(0);
    auto p=plan.presets.at(0);
    Mind m;
    m.contacts.push_back({-6,4,1,-5,Source::sight,{0,1,-20},10,-1,1,0});
    Choice d;
    Self self{{0,1,0},1,2,true,true,true,false,false,0};
    auto& c=m.contacts[0];
    auto decide=[&](int t){c.seen=t;choose(d,b,m,p,self,t);};
    decide(10);assert(d.task==Task::observe);
    for(int t=15;t<=70;t+=5)decide(t);
    assert(d.task==Task::engage);
    b.engagement=Permission::never;decide(75);assert(d.task!=Task::engage);
    b.engagement=Permission::identified;
    c.source=Source::radio;decide(80);assert(d.task!=Task::engage);
    c.source=Source::sight;c.team=2;decide(85);assert(d.task!=Task::engage);
    self.loaded=false;decide(90);assert(d.task==Task::reload);
    c.source=Source::noise;c.team=0;c.cue=int(Cue::crack);self.loaded=true;
    decide(95);assert(d.stress>0 && d.task!=Task::engage);
    b.control=Mode::passive;decide(100);assert(d.task==Task::duty);
    auto start=[&]{
        auto a=std::make_unique<RangeState>(nullptr,w.casualty);
        a->initialise(w);return a;
    };
    auto a=start();auto copy=start();
    auto step=[&](RangeState& state){assert(state.tick(w,map.collision,{}));};
    for(int t=0;t<90;++t)step(*a);
    Bytes bytes;
    StateArchive{bytes,false}.state(*a,w);
    StateArchive{bytes,true}.state(*copy,w);
    for(int t=90;t<490;++t){
        step(*a);step(*copy);
        assert(a->senses==copy->senses);

    }
    int shots=0;
    for(auto& [id,actor]:a->participants){
        std::cout<<"actor "<<id<<" shots "<<actor.weapon.shots<<std::endl;
        shots+=actor.weapon.shots;
    }
    for(auto& choice:a->senses.data.choices)
        std::cout<<tasks[int(choice.task)]<<" "<<reasons[int(choice.reason)]<<" focus "<<choice.focus<<std::endl;
    std::cout<<"round countdown "<<a->senses.data.roundDelay<<std::endl;
    assert(shots>0 && a->senses.data.roundDelay>0);
    auto sim=std::make_unique<Simulation>(w,map.collision,Capture::diagnostic);
    auto ticket=sim->ticket();
    Input idle;
    for(int i=0;i<600;++i)assert(sim->pump(std::chrono::milliseconds(10),idle));
    assert(!sim->accepts(ticket));
    assert(sim->verify());
    auto empty=start();
    empty->participants[2].connected=true;
    {
        Inventory::Scope wearer(empty->inventory,empty->actors.get(1).host);
        while(empty->inventory.loaded())empty->inventory.cycle();
        empty->inventory.spend();
        assert(empty->inventory.replacement()>=0);
    }
    for(int i=0;i<550;++i)step(*empty);
    assert(empty->participants.at(1).weapon.insertions>0);
    auto hand=start();
    hand->participants[2].connected=true;
    for(int t=0;t<200;++t)step(*hand);
    assert(hand->participants.at(2).weapon.shots==0 && hand->senses.data.choices.at(1).reason==Why::human);
    MissionProgram program;program.name="decision-probe";
    program.source=R"(mission.onStart(()=>{
        mission.selectDecisions(1,"core.infantry_decisions");
        mission.scoreAI(1,"observe",s=>s.stress+1);
        mission.commandAI(1,"pause");
        if(!mission.decision(1).profile)throw Error("profile missing");
    });)";
    MissionScript script;script.advance(program,hand->scriptInput());
    assert(hand->senses.data.choices[0].paused && hand->senses.data.choices[0].bias[1]>=1);
    std::cout<<"PASS permission, delayed recognition, handover, live shots, script and restore"<<std::endl;
    b=plan.decisions.profiles.at(0);
    for(int n:{100,200,500,1000}){
        std::vector<Choice> choices(n);
        std::vector<Mind> minds(n);
        for(auto& mind:minds)for(int i=0;i<8;++i)
            mind.contacts.push_back({i+1,4,1,-5,Source::sight,{float(i),1,-20},10,-1,1,0});
        std::vector<double> times;
        times.reserve(500);
        unsigned work=0;
        for(int t=1;t<=600;++t){
            auto begin=std::chrono::steady_clock::now();
            for(int i=0;i<n;++i){
                auto& choice=choices[i];
                if(t<=(i%10) || choice.next>t)continue;
                for(auto& record:minds[i].contacts)record.seen=t;
                self.id=i+1;
                choose(choice,b,minds[i],p,self,t);
                if(t>100)++work;
            }
            if(t>100)times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count());
        }
        std::sort(times.begin(),times.end());
        std::cout<<n<<" evals="<<work<<" p50_us="<<times[249]<<" p95_us="<<times[474]<<" p99_us="<<times[494]<<std::endl;
    }
}
