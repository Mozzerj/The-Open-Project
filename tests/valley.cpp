// Headless acceptance test for a packaged alpine survey or its renamed mod.
// Load the mission through the normal catalogue. Exercise the landscape workers,
// ground upload attributes and atmosphere inputs without starting a renderer.
#include "../src/range/content.hpp"
#include "../src/range/surface_data.hpp"
#include <chrono>
#include <iostream>
#include <thread>
using namespace top::range;
using namespace top::range::island;
using top::content::check;

namespace {
// The soil and shader must see the same snow, including where a regional
// rock field overlaps a habitat. A road or live rut needs its own layout.
void surfaceAttributes() {
    SoilMap map;
    map.half=256;
    map.side=2;
    map.habitats.assign(4,0);
    map.localSnow=true;
    map.snowCover[0]=.5f;
    map.region.assign(4*4,33+36); // .8 snow storage
    map.winter.y=.25f;
    map.bedTint=1;
    map.bedStyle=1.84f;
    SurfaceData view;
    view.staging.resize(12);
    for(auto& vertex:view.staging) {
        vertex.source.colour={1,.75f,.25f};
        vertex.source.material=20;
    }
    view.staging[1].source.pattern.z=14;
    for(int i=8;i<12;++i) view.staging[i].source.colour.y=-1;
    view.prepareBed({0,0,32},map,4);
    for(int i=0;i<12;++i) {
        auto& v=view.staging[i].source;
        if(i>=4 && i<8) {
            check(std::abs(1+v.pattern.x-.4f)<.0001f && v.pattern.z==-2,"Lost habitat or geological snow");
        } else {
            check(v.colour.x==1 && v.pattern.z==(i==1 ? 14 : 0),"Rock tint replaced road or rut depth");
        }
    }
}

// The reflection texture uses the same world transform and height datum as
// the terrain shader. Isolate the height encoding by turning off canopy cover.
void checkReflection() {
    auto test=std::make_shared<Bindings>();
    test->survey=installed->survey;
    auto settings=std::make_shared<SessionAssets>();
    test->assets=settings;
    BindingScope scope(test);
    auto data=std::make_unique<SurfaceData>();
    check(data->reflectionPixels().empty(),"Disabled water allocated a survey");
    settings->density=0;
    settings->waterReflection=1;
    auto pixels=data->reflectionPixels();
    auto& map=activeMap();
    int n=data->reliefSide;
    auto& heights=data->lakeHeights;
    check(pixels.size()==4u*n*n && pixels==data->reflectionPixels(),"Unstable reflection texture");
    for(int j=0;j<n;j+=27) for(int i=0;i<n;i+=27) {
        int k=j*n+i;
        uint16_t code;
        std::memcpy(&code,pixels.data()+2*k,sizeof code);
        float y=heights[0]+heights[1]*code/65535;
        float x=(i+.5f)*heights[2]-data->lakeCoords[0]+map.plan.origin.x;
        float z=(j+.5f)*heights[2]-data->lakeCoords[1]+map.plan.origin.z;
        auto expected=island::survey(map.plan,x,z).land.metres-map.roadLevel;
        check(!pixels[2*(n*n+k)] && std::abs(y-expected)<.001f+heights[1]/131070,"Water reflection coordinates");
    }
}

void survey(const SoilMap& map) {
    check(assets().regional && map.side && map.habitats.size()==map.cells.size() &&
          map.environment.size()==map.cells.size(),"Missing habitat or environment grid");
    check(map.region.size()==4*map.cells.size() && !map.strata.empty() &&
          map.snowTiles.size()==map.strata.size() && map.scanSize && map.scanSnow.z>0,
          "Missing local bed, regional snow or rock scan");
    int count=0,banks=0;
    const float datum=activeMap().roadLevel;
    for(int z=0;z<2*map.half;z+=256) for(int x=0;x<2*map.half;x+=256) {
        auto key=PatchKey{x-map.half-map.originX,z-map.half-map.originZ,256};
        auto patch=samplePatch(key);
        auto it=map.bedLevels.find({x,z,256});
        check(it!=map.bedLevels.end() && patch.low==it->second.low && patch.high==it->second.high &&
              patch.error>=it->second.error && std::isfinite(patch.error) && std::isfinite(patch.y[8][8]),
              "Missing survey bounds or local page");
        // The lake is higher than sea level. At a dry corner above its
        // surface the plane continues under the bank with negative depth.
        auto page=compilePatch(key,patch);
        auto level=[&](Vec p){return map.level(p.x+map.originX,p.z+map.originZ)-datum;};
        for(size_t i=0;i+6<=page->mesh.size();i+=6) {
            auto* quad=page->mesh.data()+i;
            if(quad->material!=39 || quad->colour.z<0) continue; // ignore pools
            float lake=-datum;
            for(int k=0;k<6;++k) lake=std::max(lake,level(quad[k].pos));
            for(int k=0;k<6;++k) {
                auto p=quad[k].pos;
                int step=key.width/patchSide;
                float ground=patch.y[(int(p.z)-key.z)/step][(int(p.x)-key.x)/step];
                float expected=level(p);
                if(expected==-datum && lake>expected && ground>=lake) {
                    expected=lake;
                    ++banks;
                }
                check(std::abs(p.y-expected)<.001f && std::abs(quad[k].colour.x-(expected-ground))<.001f,
                      "Lake water disappeared or crossed a dry bank");
            }
        }
        ++count;
    }
    check(banks>0,"No dry bank corners exercised");
    std::cout<<"survey_pages="<<count<<" dry_bank_vertices="<<banks<<" local_tiles="<<map.strata.size()<<'\n';
}

// Test the view during publication as well as once it settles. A parent is
// valid until all four children are ready. Decorations cannot fill a hole.
void coverage(const Pages& visible,const std::vector<Vec>& points) {
    for(auto point:points) {
        int owners=0;
        for(auto& [k,page]:visible)
            if(!k.layer && k.x<=point.x && point.x<k.x+k.width && k.z<=point.z &&
               point.z<k.z+k.width && !page->mesh.empty()) ++owners;
        check(owners==1,"Missing or overlapping visible terrain");
    }
}

void exercise(Soil& soil,const Terrain& terrain) {
    using Clock=std::chrono::steady_clock;
    Landscape pages;
    const Vec eye{0,240,-430},north{0,0,-1};
    auto view=[&](Vec gaze,int pixels,bool settle) {
        const Vec right{-gaze.z,0,gaze.x};
        std::vector<Vec> probes;
        for(float depth:{512.f,1024.f,1536.f,2048.f}) for(float side:{-.45f,0.f,.45f}) {
            auto p=eye+gaze*depth+right*(side*depth);
            if(terrain.contains(p.x,p.z) && std::abs(terrain.ground(p.x,p.z)-eye.y)<.55f*depth)
                probes.push_back(p);
        }
        check(!probes.empty(),"Expected ground in the valley view");
        auto deadline=Clock::now()+std::chrono::seconds(20);
        int quiet=0;
        for(;;) {
            auto& visible=pages.update(eye,gaze,right,16.f/9,1080.f/1.24f,5000,float(pixels),1,&soil);
            coverage(visible,probes);
            if(!settle) return;
            quiet=pages.waiting() ? 0 : quiet+1;
            if(quiet==30) {
                auto deferred=pages.deferredForCapacity();
                check(pixels==1 ? deferred>0 : deferred==0,"Unexpected capacity pressure at settled view");
                RenderStats stats;
                pages.sample(stats);
                check(stats.visibleMeshBytes>0 && stats.residentPages>=visible.size(),"Invalid cache diagnostics");
                std::cout<<"pixels="<<pixels<<" deferred="<<deferred<<" visible="<<visible.size()
                         <<" resident="<<stats.residentPages<<" bytes="<<stats.visibleMeshBytes<<'\n';
                return;
            }
            check(Clock::now()<deadline,"Valley streaming failed to settle");
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
    };
    // Stress the bounded cache, then turn before the replacement jobs can
    // finish. Returning to normal detail must clear the deferred requests.
    view(north,3,true);
    view(north,1,true);
    for(Vec gaze:{Vec{1,0,0},Vec{0,0,1},Vec{-1,0,0},north}) view(gaze,1,false);
    view(north,3,true);
}
}

int main(int argc,char** argv) {
    check(argc==3,"Expected package directory and qualified mission ID");
    data::Library library("assets/package.json",argv[1],false);
    auto& mission=library.missions.at(argv[2]);
    mission.install();
    Scene scene(mission.layout);
    mission.prepare(scene);
    auto& authored=library.catalog.link(library.catalog.records.at(mission.id),"world","world");
    Player player{};
    Score score{};
    EffectFrame effects;
    Pages visible;
    RenderFrame frame{player,{},score,false,false,0,0,{},{},0,0,effects};
    frame.scenery=&visible;
    auto air=frame.airProfile();
    check(std::abs(air.x*authored.number("visibility_m",10,1000000)-3.912)<.0001 &&
          std::abs(air.y-authored.number("upper_haze",0,1))<.0001 &&
          std::abs(air.z*authored.number("fog_height_m",1,10000)-1)<.0001,
          "Atmosphere inputs differ from the package");
    surfaceAttributes();
    checkReflection();
    survey(activeMap().plan.ground);
    Soil soil;
    soil.start(scene.world.soilArea);
    scene.world.terrain.soil=&soil;
    exercise(soil,scene.world.terrain);
}
