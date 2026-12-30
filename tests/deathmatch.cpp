// Public add-on integration and individual life regression. Run against
// the same roster, geometry, script and stock as the playable mission.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include <cassert>
#include <iostream>
#include <chrono>
using namespace top::range;
static int exercise(const std::string& missionId,int argc,char** argv){
    data::Library packages("assets/package.json","assets/maps/sandbox/package.json",argc>3,{},missionId);
    auto& m=packages.missions.at(missionId);
    m.install();Scene scene(m.layout,false);m.prepare(scene);
    auto& w=scene.world;
    assert(w.replacements && w.script);
    bool baseline=argc>2 && std::string_view(argv[2])=="baseline";
    if(baseline)w.replacements.reset();
    auto s=std::make_unique<RangeState>(nullptr,w.casualty);
    s->initialise(w);
    auto& match=s->match;
    assert(match.slots.size()==(baseline?0:16));
    auto step=[&](Input cmd={}){
        if(!s->tick(w,scene.collision,cmd))throw std::runtime_error("Authority rejected tick");
    };
    step();
    assert(s->script.routes.size()==15);
    std::cout<<"roster "<<s->actors.size()<<" kit "<<s->inventory.count()<<" solids "<<w.solids.size()<<std::endl;
    if(argc>1){
        std::vector<double> times;
        for(int i=0;i<std::stoi(argv[1]);++i){
            auto start=std::chrono::steady_clock::now();
            step();
            times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
            if(i%1000==999){
                if(argc>2 && std::string_view(argv[2])=="trace")for(size_t j=0;j<15;++j){
                    auto& d=s->senses.data.choices[j];
                    auto v=s->actors.at(j).feet();
                    std::cout<<j<<" "<<v.x<<","<<v.z<<" task "<<int(d.task)<<" why "<<int(d.reason)<<" focus "<<d.focus<<" seen "<<d.seen<<"\n";
                }
                int shots=0;
                for(auto& [id,a]:s->participants)shots+=a.weapon.shots;
                std::cout<<i+1<<" score "<<match.score[0]<<" / "<<match.score[1]<<" shots "<<shots
                    <<" Z "<<s->actors.at(0).feet().z<<" vs "<<s->actors.at(7).feet().z<<" kit "<<s->inventory.count()<<std::endl;
            }
        }
        std::sort(times.begin(),times.end());
        for(int q:{50,95,99})std::cout<<q<<"% tick ms "<<times[times.size()*q/100]<<std::endl;
        return 0;
    }
    auto blocked=w;
    auto rule=std::make_shared<Reinforcements>(*w.replacements);
    rule->exclusion=1000;
    blocked.replacements=rule;
    assert(!match.choose(*s,blocked,scene.collision,8));
    auto friendly=match;
    friendly.hit(match.slots[2].host,0,1);
    friendly.death(2,2,*rule);
    assert(friendly.score[0]==-1 && !friendly.slots[0].kills);
    auto old=s->actors.handle(8),other=s->actors.handle(1);
    auto victim=match.slots[8].host;
    match.hit(victim,match.slots[1].host,0);
    match.hit(victim,0,1);
    s->actors.actionPatient(victim).vitals.die();step();
    assert(match.score[0]==1 && match.slots[1].assists==1 && match.slots[8].deaths==1);
    for(int i=0;i<999;++i)step();
    assert(s->actors.handle(8)==old);
    step();
    std::cout<<"new life "<<match.slots[8].life<<" due "<<match.slots[8].due<<std::endl;
    assert(s->actors.handle(8)!=old && !s->actors.identity(old) && s->actors.handle(1)==other);
    assert(s->actors.patient(victim)->vitals.awake() && match.slots[8].life==2 && match.fallen.size()==1);
    assert(match.score[0]==1 && match.slots[0].kills==1);
    s->health.vitals.life=infantry::Life::unconscious;
    step();
    assert(!match.slots[0].due);
    Input surrender{};surrender.giveUp=true;step(surrender);
    assert(match.slots[0].deaths==1);
    for(int i=0;i<1000;++i)step();
    assert(s->health.vitals.awake() && match.slots[0].life==2 && s->inventory.hasRifle());
    auto& kit=s->inventory;
    auto previous=kit.count();
    assert(kit.remains.size()==2 && kit.remains[0].host!=kit.remains[1].host);
    auto first=match.fallen[0].body.kit.rifle;
    assert(first>=0 && kit.where(first).host==kit.remains[0].host);
    auto helmet=match.fallen[0].body.kit.head;
    assert(helmet>=0);
    Transfer loot{helmet,kit.where(helmet),Store::head};
    assert(kit.move(loot,false)==Result::unreachable);
    GroundAccess nearby;
    nearby.nearby.soldier=kit.remains[0].host;
    assert(kit.move(loot,false,nearby)==Result::ok);
    auto last=match.fallen.back().expiry;
    match.cleanup(kit,*rule,last);
    assert(match.fallen.empty() && kit.where(first)==Store::ground);
    match.cleanup(kit,*rule,last-rule->body+rule->abandoned);
    assert(kit.where(first)==Store::none && kit.first(Store::head)==helmet);
    for(int i=0;i<12;++i){
        match.slots[8].died=14000+i*13000;
        match.replace(*s,w,8,{0,0,-101});
        match.cleanup(kit,*rule,match.slots[8].died+rule->abandoned);
        assert(kit.count()==previous && match.fallen.empty());
    }
    step(Input{reset});
    assert(match.score[0]==0 && match.fallen.empty() && match.slots[8].life==1);
    for(size_t i=0;i<s->actors.size();++i)
        assert(s->actors.handle(s->actors.placement(i).id).slot==i);
    step();
    assert(s->script.routes.size()==15);
    std::cout<<"PASS individual lives, scoring, give up and isolation"<<std::endl;
    return 0;
}
int main(int argc,char** argv) {
    // Keep the timed fixture unchanged. Exercise both public layouts in CI.
    if(argc==1) exercise("sandbox.freight",argc,argv);
    return exercise("sandbox.deathmatch",argc,argv);
}
