// Regional terrain regression: test the actual packaged heightfield and
// shared presentation mesh after characters and wheel contacts, without a GPU.
#include "../src/range/content.hpp"
#include "../src/range/landscape.hpp"
#include "../src/range/surface_data.hpp"
#include <iostream>

using namespace top::range;
using namespace top::range::island;
using top::content::check;

// Decode the uploaded stream as ridge.vert does. Check independently against
// the physical groove and persistent snow after walking, wheels and restore.
static void checkMark(const infantry::BodyVertex& v,const Soil& soil) {
    if(v.material<20 || v.material>=32) return;
    auto n=soil.sample(v.pos);
    float groove=v.colour.y<0 ? soil.area.map->initialWear(v.pos.x,v.pos.z) : 0.f;
    float expected=1-(1-.32f*n.wear())*(1-std::clamp(5*groove,-.09f,.48f));
    float combined=(v.material-int(v.material))*1024;
    float wear=combined-int(combined);
    if(wear>.75f) wear-=1;
    check(int(combined)==std::clamp(n.snow,0,900) && std::abs(wear-expected)<.001f,
          "Terrain wear or compressed snow lost during upload");
    if(v.colour.y<0 && soil.weather.layout && soil.weather.layout->rutFill>0) {
        int mm=std::clamp(int(std::round(groove*1000))+n.depth,0,255);
        check((int(v.pattern.z)/2)%256==mm,"Terrain wear changed the film depth");
    }
}

struct Edge { int low,high; float a,b; };
using EdgeLines=std::map<std::pair<int,int>,std::array<std::vector<Edge>,2>>;

static void edges(EdgeLines& lines,const Patch& patch) {
    // The common 5 mm grid represents 10, 12.5, 25 and 50 cm vertices.
    auto unit=[](float f){return int(std::round(f*200));};
    for(size_t i=0;i+5<patch.mesh.size();i+=6) {
        auto a=patch.mesh[i].pos,c=patch.mesh[i+1].pos,b=patch.mesh[i+2].pos,d=patch.mesh[i+4].pos;
        if(patch.mesh[i].material<20 || patch.mesh[i].material>=32 || a.x>=c.x || a.z>=c.z) continue;
        auto add=[&](Vec l,Vec h,int axis,int side) {
            int k=unit(axis?l.z:l.x);
            int lo=unit(axis?l.x:l.z),hi=unit(axis?h.x:h.z);
            lines[{axis,k}][side].push_back({lo,hi,l.y,h.y});
        };
        add(a,d,0,1); add(b,c,0,0); add(a,b,1,1); add(d,c,1,0);
    }
}

struct SeamResult { int gaps{},pairs{}; float maximum{}; };
static SeamResult separation(EdgeLines& lines) {
    SeamResult result;
    for(auto& [key,pair]:lines) {
        for(auto& side:pair)
            std::sort(side.begin(),side.end(),[](auto a,auto b){return a.low<b.low;});
        size_t i=0,j=0;
        while(i<pair[0].size() && j<pair[1].size()) {
            auto a=pair[0][i],b=pair[1][j];
            int lo=std::max(a.low,b.low),hi=std::min(a.high,b.high);
            if(lo<hi) {
                auto y=[](Edge s,int k){return std::lerp(s.a,s.b,float(k-s.low)/(s.high-s.low));};
                float diff=std::max(std::abs(y(a,lo)-y(b,lo)),std::abs(y(a,hi)-y(b,hi)));
                ++result.pairs;
                if(diff>.0001f) ++result.gaps;
                result.maximum=std::max(result.maximum,diff);
            }
            if(a.high<=b.high) ++i;
            if(b.high<=a.high) ++j;
        }
    }
    return result;
}

int main(int argc,char** argv) {
    check(argc>=2 && argc<=5,"Expected packaged manifest, optional Mods, mission and measure flag");
    bool measure=argc==5 && std::string_view(argv[4])=="measure";
    check(argc<5 || measure,"Unknown mode");
    data::Library lib(argv[1],argc>=3 ? argv[2] : "");
    auto mission=lib.missions.at(argc>=4 ? argv[3] : "bothnia.explore");
    mission.install();
    Scene scene(mission.layout);
    mission.deformable=true; // This probe explicitly exercises physical ground.
    mission.prepare(scene);
    Soil soil;
    soil.start(scene.world.soilArea);
    scene.world.terrain.soil=&soil;
    check(soil.regional() && soil.area.map->routes.worn,"Expected regional road scenario");
    std::array<PatchKey,4> keys{{{-32,-224,32},{0,-224,32},{-32,-192,32},{0,-192,32}}};
    std::array<std::shared_ptr<const Patch>,4> bases;
    std::array<RoadCuts,4> roads;
    for(size_t i=0;i<keys.size();++i) {
        bases[i]=compilePatch(keys[i],samplePatch(keys[i]));
        roads[i].build(keys[i],*soil.area.map);
    }
    bool failed=false;
    auto verify=[&](const char* label,Vec focus,float radius) {
        using Clock=std::chrono::steady_clock;
        EdgeLines lines;
        size_t vertices=0;
        constexpr int repeats=8;
        std::array<double,repeats> times{};
        for(auto& duration:times) {
            auto at=Clock::now();
            std::array<std::shared_ptr<const Patch>,4> pages;
            for(size_t i=0;i<keys.size();++i)
                pages[i]=rutMesh(keys[i],bases[i],soil,true,&roads[i],focus,radius);
            duration=std::chrono::duration<double,std::milli>(Clock::now()-at).count();
            if(&duration==&times.back()) {
                // The stitched mesh still contains every displaced 10 cm
                // contact sample at its physical ground height.
                std::map<std::pair<int,int>,float> heights;
                SurfaceData render;
                for(size_t j=0;j<pages.size();++j) {
                    auto& page=pages[j];
                    // Vulkan uses this same preparation. The new
                    // topology must still fit the compact indexed quad path.
                    check(render.preparePage(keys[j],*page,&soil),"Lost indexed terrain format");
                    check(render.staging.size()==page->mesh.size()/6*4,"Incorrect indexed terrain count");
                    for(size_t k=0;k<render.staging.size();++k) {
                        constexpr int corner[]{0,1,2,4};
                        auto& v=render.staging[k];
                        check(v.source.pos==page->mesh[k/4*6+corner[k%4]].pos &&
                              std::isfinite(v.normal.x) && std::isfinite(v.normal.y) && std::isfinite(v.normal.z),
                              "Invalid stitched upload vertex");
                    }
                    edges(lines,*page);
                    vertices+=page->mesh.size();
                    for(size_t i=0;i+5<page->mesh.size();i+=6) {
                        auto a=page->mesh[i].pos,c=page->mesh[i+1].pos;
                        if(a.x>=c.x || a.z>=c.z || page->mesh[i].material==39) continue;
                        for(size_t k=0;k<4;++k) checkMark(render.staging[i/6*4+k].source,soil);
                        for(size_t k=i;k<i+6;++k) {
                            auto p=page->mesh[k].pos;
                            heights[{int(std::round(p.x*200)),int(std::round(p.z*200))}]=p.y;
                        }
                    }
                }
                for(auto& [tile,values]:soil.tiles) for(auto& [index,node]:values.nodes) if(node.depth) {
                    auto p=soil.position(tile,index);
                    if(p.x < -32 || p.x > 32 || p.z < -224 || p.z > -160) continue;
                    auto it=heights.find({int(std::round(p.x*200)),int(std::round(p.z*200))});
                    check(it!=heights.end() && std::abs(it->second-scene.world.terrain.ground(p.x,p.z))<.003f,
                          "Lost physical terrain sample");
                }
            }
        }
        std::sort(times.begin(),times.end());
        auto result=separation(lines);
        std::cout<<label<<" pairs "<<result.pairs<<" gaps "<<result.gaps<<" max mm "<<result.maximum*1000
                 <<" vertices "<<vertices<<" build median ms "<<(times[3]+times[4])*.5<<std::endl;
        check(result.pairs>0,"Missing surface");
        failed|=result.gaps!=0;
    };
    verify("before",{0,0,-175},32);
    Player walker;
    walker.feet={2,scene.world.terrain.ground(2,-182),-182};
    for(int tick=0;tick<450;++tick) {
        scene.world.tick(walker,{forward});
        soil.commit();
    }
    check(!soil.tiles.empty() && walker.feet.z<-192,"Footsteps did not cross page boundary");
    verify("walk",{0,0,-175},32);
    // Repeat actual wheel contacts across the other page boundary.
    for(int i=0;i<40;++i) {
        ContactPatch wheel{{-2+.1f*i,0,-192.2f},{1,0,0},.5f,.35f,12000,.3f,.1f};
        soil.submit(wheel);
        soil.commit();
    }
    verify("wheels",{0,0,-175},32);
    verify("coarse authored",{0,0,-175},0);
    verify("shifted focus",{18,0,-196},32);
    Soil restored;
    restored.start(soil.area);
    check(restored.restore(soil.save()),"Terrain save failed");
    soil=std::move(restored);
    verify("restored",{0,0,-175},32);
    if(!measure) check(!failed,"Mixed-resolution terrain crack");
}
