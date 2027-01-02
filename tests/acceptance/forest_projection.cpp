// GR01 regression runner. Exercise shared foliage placement and the CPU
// mirror of Vulkan crown counts with fixed cameras and a raised survey.
#include "../../src/range/surface_data.hpp"
#include <iostream>

using namespace top::range;
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
int main() try {
    auto config=std::make_shared<SessionAssets>();
    config->canopyRange=5000;
    config->canopyGroup=64;
    auto bindings=std::make_shared<Bindings>();
    bindings->assets=config;
    BindingScope scope(bindings);
    // Exercise both branch bands at different scales and magnifications.
    // The complement may only introduce its cheaper immediate neighbour.
    for(bool regional:{false,true}) for(float zoom:{1.f,4.f}) for(int level:{2,3}) {
        float split=level==2 ? (regional ? .37f : .21f) : (regional ? .165f : .075f);
        for(float height:{5.f,18.f}) {
            float edge=height*zoom/(1.24f*split);
            float previous=0;
            for(int i=0;i<=10;++i){
                float distance=edge*(.91f+.01f*i),fade=-1;
                int selected=SurfaceData::treeDetail(distance*distance,height,zoom,regional,&fade);
                if(i<9) {
                    check(selected==level && fade>=previous && fade<=1,"Unstable foliage handoff");
                    if(i==0) check(fade==0,"Extra work outside foliage band");
                    if(i==5) check(fade>.4f && fade<.6f,"Missing intermediate coverage");
                }
                if(i==10) check(selected==level+1 && fade==0,"Foliage range extended");
                previous=fade;
            }
        }
    }
    for(int species=0;species<4;++species){
        auto last=treeModel(species,3);
        check(last.size()==42 && last.front().pos.y<0,"Crown budget or root contact");
        for(size_t i=24;i<last.size();++i){
            auto& v=last[i];
            check(int(v.material)==43+species && std::abs(v.colour.y*20.48f-.5f-v.pos.y)<.001f,
                  "Last mesh must sample the card at the same height");
        }
    }
    SurfaceData data;
    auto trees=std::make_shared<std::vector<Tree>>();
    // The last card is centred 25.46 m past the right frustum plane.
    // Its 32 m half-width still intersects the viewport.
    for(Vec root : {Vec{0,0,-76},Vec{52,0,-76},Vec{3565,0,-3200}})
        trees->push_back({root,1,0,0});
    data.prototypes(trees);
    Score score;
    EffectFrame fx;
    Player p;
    p.feet={};
    p.pitch=0;
    RenderFrame frame{p,{},score,false,false,0,0,{},{},0,0,fx};
    auto draw=[&] {data.vegetation(frame,16.f/9,[](int,const void*,size_t){});};
    draw();
    check(data.groups[cardStart].visible==1,"Edge crown dropped");
    check(data.groups[3*variants].visible==2,"Unexpected unzoomed detail");
    p.focusZoom=1.55f;
    draw();
    check(data.groups[2*variants].visible==1 && data.groups[3*variants].visible==1 && !data.groups[cardStart].visible,
          "Focus must magnify both the centre and the rectangular edges");
    p.observing=true;
    frame.pip=true;
    draw();
    check(data.groups[2*variants].visible==1 && data.groups[3*variants].visible==1 && data.groups[variants].lens.size()==1,
          "PiP changed the surround or missed the magnified tree");
    frame.pip=false;
    draw();
    check(data.groups[variants].visible==1 && data.groups[variants].lens.empty(),
          "Exclusive optic must keep the centre only");

    // A level plateau makes the required result independent of elevation.
    // Use a fresh session revision and the real terrain and habitat queries.
    auto regional=std::make_shared<Bindings>();
    config=std::make_shared<SessionAssets>();
    config->regional=true;
    config->canopyRange=1200;
    regional->assets=config;
    BindingScope active(regional);
    auto map=std::make_shared<island::Meridia>();
    regional->survey=map;
    map->roadLevel=0;
    auto& plan=map->plan;
    plan.gridSide=2;
    plan.grid.assign(4,1100.f);
    plan.origin={};
    auto& m=plan.ground;
    m.side=2;
    m.half=2048;
    m.originX=m.originZ=0;
    m.cells.assign(4,0);
    m.habitats.assign(4,0);
    data.prototypes(std::make_shared<std::vector<Tree>>());
    auto place=[&] {data.place({256,1100,-256},{0,0,-1},{1,0,0},16.f/9,Lighting{}.sunlight(),4,true);};
    place();
    unsigned nearby=0;
    for(auto& g:data.groups) for(int i=0;i<g.visible;++i) {
        auto root=g.placements[i].point;
        if(root.x>=0 && root.x<512 && root.z<-720 && root.z>=-1024) ++nearby;
    }
    check(nearby,"Entire elevated stand rejected");
    auto count=[&] {
        std::array<unsigned,2> n{};
        for(auto& g:data.groups) {n[0]+=g.visible;n[1]+=unsigned(g.lens.size());}
        return n;
    };
    auto reference=count();
    data.indirectCrowns=true;
    place();
    auto nearCounts=count();
    check(data.diagnosticCrowns && data.diagnosticLens &&
          reference[0]==nearCounts[0]+data.diagnosticCrowns &&
          reference[1]==nearCounts[1]+data.diagnosticLens,"Indirect and direct crown totals differ");
    std::cout<<"PASS rectangular focus, PiP, wide and elevated crowns, indirect counters\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
