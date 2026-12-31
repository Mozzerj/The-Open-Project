// FW03 uses public map heights to check swept clearance between route gates.
// Exercise the mission VM on a second map with narrow obstacles, an offset
// boundary and streamed tree solids. No renderer or aircraft is required.
#include "../src/range/map_height.hpp"
#include <iostream>

using namespace top::range;
namespace {
float ridge(int x,int) {return x==-8 ? 18.f : 0.f;}
void check(bool ok,const char* reason) {
    if(!ok) throw std::runtime_error(reason);
}
const std::vector<Landmark>& trees(int x,int z) {
    // The crown's physical box reaches across the 64 m cell boundary.
    static const std::vector<Landmark> stand={{{{63.9f,0,7.9f},{64.3f,21,8.1f}},Form::pine,0}};
    static const std::vector<Landmark> empty;
    return x==1 && z==0 ? stand : empty;
}
}

int main() try {
    Landmarks scenery;
    scenery.stream=trees;
    scenery.add({{{59,0,6},{63,32,10}},Form::shrub,0});
    World world(Terrain{ridge,128,nullptr,16,-8,false,&scenery});
    world.solids.push_back({{2.4f,0,-.05f},{2.5f,13,.05f}});
    // The centreline and both wingtips miss the post, but the wing does not.
    for(float x:{-5,0,5}) check(mapHeight(world,nullptr,x,0,.1f)==0,"Post on probe line");
    check(mapHeight(world,nullptr,0,0,5)==13,"Missed post between probes");
    check(mapHeight(world,nullptr,-4,12,6)==18,"Missed thin ridge");
    check(mapHeight(world,nullptr,60,8,3)==0,"Decorative shrub blocked clearance");
    check(mapHeight(world,nullptr,60,8,4)==21,"Missed neighbouring tree cell");

    // One raised 1 m midpoint with four flat 2 m corners. Its cell lies
    // off the probe centre, so only the full footprint includes the crest.
    SoilMap bed;
    bed.half=128;
    bed.pagedBed=true;
    auto& detail=bed.bedDetails[0];
    detail.assign(128*128*3,77);
    detail[3*(64*128+65)]+=40;
    World relief(Terrain{ridge,126});
    relief.terrain.surveyBed=&bed;
    const auto crest=relief.terrain.ground(3,1);
    check(std::abs(crest-.4f)<.001f,"Missing fixture relief");
    check(mapHeight(relief,nullptr,0,0,4)>=crest,"Missed 1 m centre cut");

    MissionInput input{};
    input.map=&world;
    MissionScript script;
    MissionProgram program{"clearance",R"JS(
        function rejects(type,fn) {
            try {fn();} catch(e) {if(e instanceof type) return; throw e;}
            throw Error("Missing "+type.name);
        }
        mission.onStart(()=>{
            if(mission.mapHeight(2.45,0)!==0 || mission.mapHeight(0,0,5)!==13 ||
               mission.mapHeight(-8,12)!==18 || mission.mapHeight(60,8,4)!==21)
                throw Error("Public heights disagree with physical map");
            for(let i=0;i<4;i++) mission.mapHeight(88,0,24);
            rejects(RangeError,()=>mission.mapHeight(0,0));
            mission.objective("budget");
        });
        mission.after(.01,()=>{
            if(mission.mapHeight(112,0)!==0) throw Error("Budget did not reset");
            rejects(TypeError,()=>mission.mapHeight(NaN,0));
            rejects(TypeError,()=>mission.mapHeight(0,Infinity));
            rejects(TypeError,()=>mission.mapHeight(0,0,"1"));
            rejects(RangeError,()=>mission.mapHeight(0,0,-1));
            rejects(RangeError,()=>mission.mapHeight(0,0,25));
            rejects(RangeError,()=>mission.mapHeight(112,0,1));
            rejects(RangeError,()=>mission.mapHeight(112.000001,0));
            mission.objective("checked");
        });
    )JS",{}};
    script.advance(program,input);
    check(script.objective=="budget","Map budget check did not execute");
    input.tick=1;
    script.advance(program,input);
    check(script.objective=="checked","Validation checks did not execute");
    std::cout<<"Map heights, footprint, scenery and mission query limits passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
