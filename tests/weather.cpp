// The weather regression loads an actual mission through the public registry.
// Soil checkpoints, LAN baselines and renderer samples share one authority.
#include "../src/range/replication.hpp"
#include "../src/range/content.hpp"
#include "../src/range/frame.hpp"
#include <iostream>
using namespace top::range;
using top::content::check;

static double mass(const Weather& w) {
    double sum=0;
    for(auto& cell:w.cells) sum+=cell.total();
    return sum;
}
int main(int argc,char** argv) {
    check(argc==3,"Expected Mods folder and qualified mission ID");
    data::Library library("assets/package.json",argv[1]);
    auto& mission=library.missions.at(argv[2]);
    mission.install();
    Scene scene(mission.layout,false);
    mission.deformable=true; // This probe explicitly exercises physical ground.
    mission.prepare(scene);
    RangeState state;
    state.initialise(scene.world);
    auto& ground=state.soil;
    auto& climate=ground.weather;
    check(climate.layout && climate.layout->fronts.size()>=2,"Missing climate");
    auto& m=*climate.layout;
    // Sample opposing edges at fixed survey coordinates, independent of the
    // viewer. Check the optional fields without requiring an official map.
    SoilMap verge;
    auto& routes=verge.routes;
    auto& style=routes.sections.emplace_back();
    style.width=4; style.shoulder=.6f; style.blend=8;
    std::istringstream margin("2 .5 .6 3 .1 1.95 12 .76");
    routes.margin(margin);
    std::istringstream span("0 0 -60 0 0 60 0");
    routes.span(span,1024);
    auto retained=[&](float x,float z){ return verge.loose(x,z,routes.at(x,z)); };
    int different=0,spill=0,bare=0;
    for(int z=-59;z<=59;++z) {
        different+=std::abs(retained(-2,z)-retained(2,z))>.4f;
        spill+=retained(1,z)>.5f;
        bare+=retained(-2.4f,z)<.3f;
        check(retained(6,z)==1 && retained(-6,z)==1,"Snow bank leaked past its reach");
    }
    check(different>20 && spill && bare,"Missing asymmetric snow, spill or exposed shoulders");
    std::cout<<"Snow edges "<<different<<" asymmetric samples, "<<spill<<" spills, "<<bare<<" bare"<<std::endl;
    // Wheel-only roads retain habitat snow across both shoulders and
    // the median. The aged groove is independent of seasonal live prints.
    style=RoadNetwork::Section{};
    style.width=4; style.shoulder=.6f; style.blend=8;
    std::istringstream lanes("2 .5 .6 3 1 ruts .12"),wear(".088 2 .5 .4 .3");
    routes.margin(lanes);
    routes.wear(wear);
    for(int z=-59;z<=59;++z) {
        for(float x:{-2.5f,-2.f,-1.6f,0.f,1.6f,2.f,2.5f})
            check(retained(x,z)==1,"Undriven road cleared snow");
        for(float x:{-1.f,1.f})
            check(std::abs(retained(x,z)-.12f)<.001f,"Missing wheel track");
    }
    check(style.lipRatio==.26f,"Legacy ridge changed");
    style.rut=0;
    std::istringstream worn(".088 2 .56 .4 .3 15 .012 .51 .43");
    routes.wear(worn);
    check(style.lipRatio==.43f && routes.cut(1.45f,0)<-.015f &&
          routes.cut(1,0)>.025f && retained(1.45f,0)==1,"Raised lip or cut missing");
    Water hollow{};
    hollow.soil=m.capacity;
    check(hollow.film(80,0,.6f).liquid==0,"Saturation created standing water");
    hollow.pond=2;
    auto filled=hollow.film(80,0,.6f);
    check(filled.liquid>hollow.film(0,0,.6f).liquid && hollow.film(80,1,.6f).liquid==0,"Rut drainage");
    hollow.ice=hollow.pond; hollow.pond=0;
    check(hollow.film(80,0,.6f).frozen==filled.liquid && !hollow.film(80,0,.6f).liquid,"Frozen rut");
    Lighting display;
    auto mixed=climate;
    for(auto& cell:mixed.cells) {cell.pond=3; cell.ice=12;}
    display.conditions(mixed);
    for(auto row:display.seasons) {
        check(int(row[3])==0xffffff,"Lost ice coverage during thaw");
        for(int i=0;i<3;++i)
            check((int(row[i])&0xf00f00)==0x800800,"Lost liquid beneath ice");
    }
    display.conditions(climate);
    check(display.foliageSnow()>=0,"Uniform snow missed the foliage fast path");
    display.seasons.back()[2]=display.foliageSnow()>0 ? 0.f : 65536.f;
    check(display.foliageSnow()<0,"Patchy snow lost its local sample");
    Calendar leap{2028,2,28,23,1};
    check(unsigned(leap.date(1).day())==29 && unsigned(leap.date(25).month())==3,"Leap day");
    Calendar year{2027,12,31,23,1};
    check(int(year.date(1).year())==2028,"New year");
    auto a=climate.air(0,0),b=climate.air(9500,18000);
    std::cout<<"Initial C "<<a.temperature<<" pond "<<climate.at(0,0).pond<<std::endl;
    check(a.temperature!=b.temperature && a.precip!=b.precip,"No regional difference");
    auto clock=[&](int steps){return std::int64_t(std::ceil(steps*100./(Weather::perHour*m.clock.rate)));};
    auto step=[&](Soil& s,int steps){s.advanceWeather(clock(steps)); s.commit();};
    Vec p={0,0,-166};
    if(m.rainSoftening>0) {
        // Keep the installed world and authority intact while changing
        // only water and frost on a second copy of this exact wheel track.
        Soil trial=ground;
        auto& water=trial.weather.cells[m.index(p.x,p.z)];
        water={};
        water.soil=m.capacity;
        water.pond=12;
        auto fresh=trial.profile(p);
        for(int i=0;i<10;++i) {
            trial.submit({p,{0,0,1},.4f,.4f,18000,3,.14f});
            trial.commit();
        }
        auto soaked=trial.profile(p);
        auto rut=trial.sample(p);
        water={};
        auto dry=trial.profile(p);
        water.frost=1;
        auto hard=trial.profile(p);
        std::cout<<"Traffic drag fresh "<<fresh.drag<<" wet "<<soaked.drag<<" dry "<<dry.drag
                 <<" frozen "<<hard.drag<<" churn "<<rut.churn<<std::endl;
        check(rut.churn>0 && soaked.drag>fresh.drag && soaked.drag>dry.drag &&
              soaked.grip<dry.grip && hard.strength>soaked.strength &&
              trial.sample(p)==rut,"Wet traffic response or recovery");
    }
    auto press=[&]{
        ground.submit({p,{0,0,1},.25f,.26f,5000,3,.16f});
        ground.commit();
    };
    press();
    auto n=ground.sample(p);
    check(n.snow>0 && !ground.prints.empty(),"No compacted snow");
    check(ground.sample({.2f,0,p.z}).snow<0 || ground.sample({.3f,0,p.z}).snow<0,"No displaced snow");
    auto save=ground.save();
    Soil replay;
    replay.start(ground.area);
    check(replay.restore(save) && replay==ground,"Snow checkpoint");
    save.pop_back();
    check(!replay.restore(save) && replay==ground,"Truncation");
    auto initialRevision=ground.revision;
    step(ground,8);
    check(climate.air(0,0).precip!=a.precip,"Front did not move");
    auto w=climate.at(0,0);
    check(w.snow>m.initialSnow/m.snowRatio && w.frost>0,"No snowfall or ground freeze");
    Lighting light;
    light.conditions(climate);
    check(light.weatherMap.z>0 && light.seasons[0][0]>0,"Missing visual field");
    Soil peer;
    peer.start(ground.area);
    lan::Packet baseline;
    baseline.conditions(climate);
    lan::Packet read(baseline.words.data(),int(baseline.words.size()*4));
    read.conditions(peer.weather);
    read.finish();
    check(peer.weather==climate,"Weather baseline");
    auto before=ground.save();
    Soil resumed;
    resumed.start(ground.area);
    check(resumed.restore(before),"Mid-storm restore");
    bool split=ground.revision!=initialRevision && !ground.prints.empty();
    step(ground,120);
    step(replay,120);
    step(resumed,120);
    // Deeper snow may need both commits to erase the marks. One
    // catch-up commit publishes just once. Compare the complete state
    // after checking the two publication counts independently.
    check(ground==resumed && ground.prints==resumed.prints,"Mid-storm replay mismatch");
    check(replay.revision==initialRevision+1 && ground.revision==replay.revision+unsigned(split),
          "Catch-up publication mismatch");
    check(ground.weather==replay.weather && ground.tiles==replay.tiles && ground.prints==replay.prints &&
          ground.environmentTicks==replay.environmentTicks && ground.area==replay.area,"Catch-up mismatch");
    check(!ground.sample(p).snow && ground.sample(p).depth==n.depth,"Thaw changed permanent ruts");
    auto wet=climate.at(0,0);
    // A January mission can remain frozen through the second front.
    // Keep the original twenty-hour check for the spring fixture.
    if(m.clock.month==1) {
        check(wet.snow>0 && wet.frost>0,"Lost winter cover");
        Weather thaw=climate;
        bool melted=false;
        for(int i=0;i<180*24*Weather::perHour && !melted;++i) {
            auto prior=thaw.at(0,0);
            auto air=thaw.air(0,0);
            thaw.advance();
            auto now=thaw.at(0,0);
            melted=air.precip>0 && air.temperature>0 && now.soil>prior.soil && now.snow<prior.snow;
        }
        check(melted,"Missing spring rain and snowmelt");
    } else check(wet.soil>w.soil && wet.snow<w.snow,"Warm rain and melt");
    Weather trial=climate;
    double start=mass(trial),in=0,out=0;
    bool ice=false,intercepted=false,summer=false,winter=false;
    for(int i=0;i<366*24*Weather::perHour;++i) {
        auto change=trial.advance();
        in+=change.input; out+=change.output;
        auto& region=trial.at(0,0);
        ice|=region.ice>0;
        intercepted|=region.canopy>0;
        summer|=region.snow==0 && region.frost==0 && trial.air(0,0).temperature>12;
        winter|=region.snow>5 && region.frost>.75f;
    }
    double error=std::abs(start+in-out-mass(trial));
    std::cout<<"Cells "<<trial.cells.size()<<" water balance relative error "<<error/in
             <<" baseline bytes "<<baseline.words.size()*4<<std::endl;
    check(error<in*.00001 && ice && intercepted && summer && winter,"Annual water cycle");
    state.contacts.tick=clock(121)-1;
    check(state.tick(scene.world,scene.collision,{}) && climate.step==121,"Live clock");
    check(state.tick(scene.world,scene.collision,{reset}) && climate.step==0 && ground.prints.empty(),"Reset");
    std::cout<<"PASS moving fronts, canopy, frost, prints, thaw, checkpoints, LAN and seasons\n";
    return 0;
}
