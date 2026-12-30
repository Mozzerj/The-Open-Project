// Exercises public simulation programs through the staged loader and real tick.
// Empty-batch violations, invalid output and campaign reconstruction are regressions.
#include "../../src/range/content.hpp"
#include "../../src/range/session.hpp"
#include <iostream>
using namespace top::range;
using top::content::check;
namespace fs=std::filesystem;
template<class F> static void reject(F f,std::string_view part){
    try{f();}catch(const std::exception& e){
        check(std::string_view(e.what()).find(part)!=std::string_view::npos,e.what());return;
    }
    throw std::runtime_error("Accepted "+std::string(part));
}
int main()try{
    auto root=fs::temp_directory_path()/("sim-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root),"Fixture directory");
    struct Cleanup{fs::path path;~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}} cleanup{root};
    fs::copy("assets/templates/Simulation",root/"mod",fs::copy_options::recursive);
    fs::copy("assets/maps/sandbox",root/"sandbox",fs::copy_options::recursive);
    std::ofstream(root/"trajectory.js")<<R"((r,n)=>{for(let i=0;i<8*n;i+=8){r[i+1]-=.05;r[i+7]=1}})";
    std::ofstream(root/"flight.json")<<R"({"id":"example","version":"1","requires":{"core":"1","simulation_example":"1"},
        "definitions":{"code":{"kind":"resource","path":"trajectory.js"},
        "integrator":{"kind":"simulation_provider","contract":"trajectory","api":1,"program":"example.code"},
        "test":{"preset":"core.grid","simulation.trajectory":"example.integrator",
                "simulation.drive":"simulation_example.drive","simulation.drive.vehicle.primary":"native"}}})";
    data::Library index("assets/package.json",root,false,{},{},true);
    for(auto& message:index.issues)throw std::runtime_error(message);
    data::Library flight(index.catalog,"example.test",false,false);
    auto& mission=flight.missions.at("example.test");
    check(!mission.chassis.curve(sim::drive),"Vehicle placement override");
    mission.install();
    Scene scene(mission.layout,false);mission.prepare(scene);
    auto state=std::make_unique<RangeState>(nullptr,scene.world.casualty);
    state->initialise(scene.world);
    state->flight.launch({0,100,0},{0,0,10});
    state->advanceRounds(scene.world,scene.collision,state->flight,0);
    check(state->flight.rounds[0].velocity.y==-.05f,"Trajectory applied twice");
    data::Library drive(index.catalog,"simulation_example.pedals",false,false);
    auto& pedals=drive.missions.at("simulation_example.pedals");
    auto curve=pedals.chassis.curve(sim::drive);
    check(curve && (*curve)(.5f)==.25f && !pedals.chassis.curve(sim::fuel),"Vehicle type override");
    data::Library play(index.catalog,"simulation_example.review",false,false);
    auto& m=play.missions.at("simulation_example.review");
    m.install();
    check(responseCurve(sim::snow) && (*responseCurve(sim::snow))(.5f)==.5f,"Weather provider");
    Scene map(m.layout,false);m.prepare(map);
    auto start=[&]{auto a=std::make_unique<RangeState>(nullptr,map.world.casualty);a->initialise(map.world);return a;};
    auto a=start(),b=start();
    check(a->providers && a->providers->assignment.at(0)==1 && a->providers->assignment.at(1)==0,"Actor override");
    auto step=[&](auto& state){check(state->tick(map.world,map.collision,{}),"Tick");};
    for(int i=0;i<90;++i)step(a);
    a->providers->memory.at(0)=17;
    Bytes bytes;StateArchive{bytes,false}.state(*a,map.world);StateArchive{bytes,true}.state(*b,map.world);
    check(b->providers->memory.at(0)==17,"Lost provider state");
    for(int i=0;i<400;++i){step(a);step(b);check(a->senses==b->senses && a->providers->memory==b->providers->memory,"Restore divergence");}
    check(!a->participants.contains(1) || !a->participants.at(1).weapon.shots,"Observation provider fired");
    // A failed group cannot publish a partial decision or silently resume.
    sim::Plan broken;
    broken.decisions.push_back({"fault","(r,n)=>{r[7]=99}",false});broken.choice[0]=1;
    sim::SimulationBatches invalid(broken,std::array{1});
    invalid.push(0,{});reject([&]{invalid.run();},"fault");reject([&]{invalid.clear();},"fault");
    check(invalid.result[0]==-1,"Published invalid output");
    for(auto src:{"(r,n)=>{while(true){}}","(r,n)=>{r[7]=NaN}","(r,n)=>{r[7]=3}","(r,n)=>{r[7]=std.loadFile('x')}"}){
        reject([&]{auto vm=sim::open({"bad",src,false});sim::sample(*vm,sim::drive,"bad");},"bad");
    }
    // Identity kernel encoded from WAT. Copy each row's first f64 into its last cell.
    const unsigned char mod[]={0,97,115,109,1,0,0,0,1,5,1,96,1,127,0,3,2,1,0,5,4,1,1,1,1,7,19,2,6,109,101,109,111,114,121,2,0,6,117,112,100,97,116,101,0,0,10,38,1,36,1,1,127,3,64,32,1,32,1,43,3,0,57,3,56,32,1,65,192,0,106,33,1,32,1,32,0,65,192,0,108,73,13,0,11,11,0,24,4,110,97,109,101,2,9,1,0,2,0,1,110,1,1,105,3,6,1,0,1,0,1,108};
    auto wasm=sim::open({"identity",std::string(reinterpret_cast<const char*>(mod),sizeof(mod)),true});
    auto identity=sim::sample(*wasm,sim::drive,"identity");
    check((*identity)(.125f)==.125f && (*identity)(1)==1,"Wasm response");
    reject([]{sim::open({"bad","invalid",true});},"bad");
    std::cout<<"PASS simulation templates, scopes, decision restore, rejection and Wasmtime"<<std::endl;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
