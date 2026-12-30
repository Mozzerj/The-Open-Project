// Offline island acceptance probe. Exercise the packaged mission's real sampler,
// stand cache, streamed mesh seams and sparse saves without requiring a GPU.
#include "../src/range/content.hpp"
#include "../src/range/landscape.hpp"
#include "../src/peak_memory.hpp"
#include "../src/range/free_camera.hpp"
#include <iostream>
using namespace top::range;
using namespace top::range::island;
using top::content::check;

int main(int argc,char** argv) {
    check(argc==3,"Expected content folder and mission");
    data::Library library("assets/package.json",argv[1],false);
    auto& mission=library.missions.at(argv[2]);
    mission.install();
    Scene scene(mission.layout);
    mission.deformable=true; // This probe explicitly exercises physical ground.
    mission.prepare(scene);
    auto& terrain=scene.world.terrain;
    auto& plan=activeMap().plan;
    auto& m=plan.ground;
    check(m.environment.size()==m.cells.size() && assets().regional && m.side && terrain.landmarks->stream,"Missing streamed habitats");
    Soil soil;
    soil.start(scene.world.soilArea);
    terrain.soil=&soil;
    {
        // A wheel one sample outside the west edge changes its shading.
        Soil marked;
        marked.start(scene.world.soilArea);
        auto [tile,offset]=marked.address({-.1f,0,-180});
        marked.record(tile,offset,SoilNode{40});
        PatchKey key{0,-192,32};
        auto base=compilePatch(key,samplePatch(key));
        auto edit=rutMesh(key,base,marked,false);
        check(marked.versionFor(0,-192,32,8) && edit!=base && edit->boundary==base->boundary,
              "Missing wheel normal across page seam");
        auto west=compilePatch({-32,-192,32},samplePatch({-32,-192,32}));
        for(unsigned i=0;i<=patchSide;++i) {
            auto a=west->boundary->side[3][i],b=base->boundary->side[2][i];
            check(a.x==b.x && a.z==b.z,"Boundary slope mismatch");
        }
    }
    if(m.routes.worn) {
        float residual=0,depth=0;
        for(int x:{-32,0}) {
            PatchKey k{x,-192,32};
            auto patch=rutMesh(k,compilePatch(k,samplePatch(k)),soil);
            for(size_t i=0;i<patch->mesh.size();++i) {
                auto& v=patch->mesh[i];
                auto p=v.pos;
                // Exclude vertical seam skirts, which extend below the surface.
                auto a=patch->mesh[i-i%6].pos,b=patch->mesh[i-i%6+1].pos;
                if(a.x==b.x || a.z==b.z || v.material==39 || std::abs(p.x)>4 || p.z<=-191 || p.z>=-161) continue;
                depth=std::max(depth,m.initialWear(p.x,p.z));
                residual=std::max(residual,std::abs(p.y-terrain.ground(p.x,p.z)));
            }
        }
        std::cout<<"Track depth "<<depth<<" maximum bed discrepancy "<<residual
                 <<" erosion tiles "<<m.erosion.size()<<std::endl;
        check(residual<.003f && soil.tiles.empty(),"Road mesh disagrees with collision bed");
    }
    // Return trips must leave neither a fixed foreground nor a hole at spawn.
    auto& world=scene.world;
    check(scene.mesh.empty() && !world.landscape && world.forest && world.forest->empty() &&
          !soil.fineCount(),"Pinned scenery on regional map");
    check(ray({0,terrain.ground(0,0)+3,0},{0,-1,0},10,0)>0,"Missing spawn ground");
    {
        Landscape pages;
        for(int pass=0;pass<6;++pass) {
            Vec eye{0,120,pass%2 ? 14000.f : -170.f};
            auto& visible=pages.update(eye,{0,0,-1},{1,0,0},1.78f,870,10000,3);
            int near=0;
            for(auto& [k,page]:visible)
                if(k.layer && std::abs(k.x)<512 && std::abs(k.z)<512) ++near;
            std::cout<<"Camera "<<eye.z<<" origin detail "<<near<<" visible "<<visible.size()<<std::endl;
            check((near>0)==(pass%2==0),"Origin detail residency");
        }
    }
    using clock=std::chrono::steady_clock;
    auto start=clock::now();
    int cells=0,trees=0,rocks=0,logs=0;
    std::array<int,26> counts{},stems{};
    std::array<Vec,26> sites{};
    for(int j=(-m.half-m.originZ)/64;j<(m.half-m.originZ)/64;++j)
        for(int i=(-m.half-m.originX)/64;i<(m.half-m.originX)/64;++i) {
            auto& lot=stand(i,j);
            ++cells;
            float x=i*64+32,z=j*64+32;
            auto key=m.habitat(x+m.originX,z+m.originZ);
            float y=terrain.ground(x,z);
            check(std::isfinite(y),"Missing relief");
            if(y+activeMap().roadLevel>m.level(x+m.originX,z+m.originZ)+.2f) {
                ++counts[key];
                if(counts[key]==1 || (scatter(unsigned(cells))%counts[key])==0) sites[key]={x,y,z};
            }
            for(auto& t:lot.trees) {
                auto p=t.root;
                check(Landmarks::index(p.x)==i && Landmarks::index(p.z)==j,"Tree crossed ownership edge");
                auto code=m.habitat(p.x+m.originX,p.z+m.originZ);
                check(assets().habitats[code].trees>0 && dry(p),"Tree in exclusion zone");
                if(trees%211==0) check(std::abs(terrain.ground(p.x,p.z)-p.y)<.001f,"Floating tree");
                if(m.routes.hasMargins) {
                    auto hit=m.routes.at(p.x+m.originX,p.z+m.originZ);
                    if(hit.span>=0) {
                        auto& section=m.routes.sections[m.routes.spans[hit.span].section];
                        check(section.trunks<0 || hit.distance+.001f>=section.width*.5f+section.young,"Tree in road clearance");
                    }
                }
                ++trees; ++stems[code];
            }
            for(auto& item:lot.solids) {
                rocks+=item.form==Form::rock;
                logs+=item.form==Form::timber;
            }
        }
    std::cout<<"Cells "<<cells<<" trees "<<trees<<" rocks "<<rocks<<" timber "<<logs<<" seconds "
             <<std::chrono::duration<double>(clock::now()-start).count()<<std::endl;
    check(trees && rocks && logs && soil.tiles.empty(),"Coverage or read mutation");
    for(int k=0;k<26;++k) if(counts[k]) {
        auto p=sites[k];
        int i=Landmarks::index(p.x),j=Landmarks::index(p.z);
        auto ref=grow(i,j);
        auto& lot=stand(i,j);
        check(ref.trees.size()==lot.trees.size() && ref.solids.size()==lot.solids.size(),"Regrowth drift");
        for(size_t n=0;n<ref.trees.size();++n)
            check(ref.trees[n].root==lot.trees[n].root && ref.trees[n].species==lot.trees[n].species,"Tree drift");
        int solids=0;
        terrain.landmarks->visit(i*64,j*64,i*64+64,j*64+64,[&](const Landmark&){++solids;});
        check(solids==int(lot.solids.size()),"Collision mismatch");
        auto stamp=clock::now();
        size_t vertices=0;
        for(int b=j-3;b<=j+3;++b) for(int a=i-3;a<=i+3;++a)
            vertices+=floorDetail(a,b,true).size()+floorDetail(a,b,false).size();
        std::cout<<char('A'+k)<<" cells "<<counts[k]<<" trees "<<stems[k]<<" at "<<p.x<<" "<<p.z
                 <<" cover vertices "<<vertices<<" us/cell "
                 <<std::chrono::duration<double,std::micro>(clock::now()-stamp).count()/49<<std::endl;
    }
    // Inspect the water geometry itself, including shared edges and pools.
    // One kilometre samples supplement the survey-wide stand ownership pass.
    int waterPoints=0,pondPoints=0;
    std::map<std::pair<int,int>,float> lines;
    for(int k=0;k<26;++k) if(counts[k]) {
        auto p=sites[k];
        for(int j=-3;j<=3;++j) for(int i=-3;i<=3;++i) {
            PatchKey key{int(p.x)+i*32,int(p.z)+j*32,32};
            auto patch=compilePatch(key,samplePatch(key));
            for(auto& v:patch->mesh) if(v.material==39) {
                check(std::isfinite(v.pos.y) && std::isfinite(v.colour.x),"Bad water sample");
                if(v.colour.z<0) {++pondPoints;continue;}
                ++waterPoints;
                auto x=int(v.pos.x),z=int(v.pos.z);
                float sampled=m.level(x+m.originX,z+m.originZ);
                float height=v.pos.y+activeMap().roadLevel;
                if(sampled==0 && height>0) {
                    // A high lake may extend below a dry bank. Prove the
                    // adjacent surface owns this height and remains buried.
                    float ground=localNode(x,z);
                    check(v.colour.x<=0 && ground>=v.pos.y &&
                          std::abs(v.pos.y-ground-v.colour.x)<.001f,"Flooded dry bank");
                    bool adjacent=false;
                    for(int dz:{-2,0,2}) for(int dx:{-2,0,2}) {
                        float lake=m.level(x+m.originX+dx,z+m.originZ+dz);
                        if(lake>0 && std::abs(lake-height)<.001f) adjacent=true;
                    }
                    check(adjacent,"Unsupported high lake corner");
                } else check(std::abs(height-sampled)<.001f,"Water level mismatch");
                auto [it,added]=lines.emplace(std::pair{x,z},v.pos.y);
                check(added || it->second==v.pos.y,"Water edge discontinuity");
            }
        }
    }
    check(waterPoints>0 && pondPoints>0,"Missing water samples");
    std::cout<<"Water vertices "<<waterPoints<<" pool vertices "<<pondPoints<<std::endl;
    int seams=0;
    for(int z=-m.half-m.originZ;z<m.half-m.originZ-64;z+=1024)
        for(int x=-m.half-m.originX;x<m.half-m.originX-64;x+=1024) {
            auto a=samplePatch({x,z,32}),b=samplePatch({x+32,z,32}),c=samplePatch({x,z+32,32});
            for(int i=0;i<=16;++i) {
                check(a.y[i][16]==b.y[i][0] && a.y[16][i]==c.y[0][i],"Crack");
                seams+=2;
            }
        }
    for(int hour:{1,7,3004}) {
        auto begin=clock::now();
        soil.advanceWeather(hour*6000);
        auto ms=std::chrono::duration<double,std::milli>(clock::now()-begin).count();
        auto p=sites[0];
        auto w=soil.weather.at(p.x,p.z);
        std::cout<<"Hour "<<hour<<" snow "<<w.snow<<" pond "<<w.pond<<" catchup ms "<<ms<<std::endl;
    }
    // Traverse the full map at the actual mission speed limit, sampling
    // every 256 m block in alternating directions. No teleport per column.
    FreeCamera fly;
    check(mission.noclip,"Flight disabled");
    fly.maximum=FreeCamera::limitUnit*mission.flightMultiplier;
    fly.toggle();
    fly.scroll(100);
    Player source{};
    source.feet={float(-m.half-m.originX+128),350,float(-m.half-m.originZ+128)};
    Input idle{};
    fly.advance(source,idle,0);
    int visits=0;
    auto flightStart=clock::now();
    for(int j=0;j<2*m.half/256;++j) {
        Input movement{j%2 ? left : right};
        for(int i=0;i<2*m.half/256;++i) {
            auto at=fly.view.camera();
            check(terrain.contains(at.x,at.z),"Noclip escaped grid");
            auto page=samplePatch({int(at.x)-128,int(at.z)-128,256});
            check(std::isfinite(page.error) && std::isfinite(page.y[8][8]),"Missing camera page");
            ++visits;
            if(i+1<2*m.half/256) fly.advance(source,movement,256/fly.speed);
        }
        Input south{back};
        fly.advance(source,south,256/fly.speed);
    }
    std::cout<<"Noclip blocks "<<visits<<" m/s "<<fly.speed<<" seconds "
             <<std::chrono::duration<double>(clock::now()-flightStart).count()<<std::endl;
    auto p=sites[0];
    // The fixed replay ends in winter for some mission clocks. Test a
    // mineral rut on the same forest corner once the ground thaws.
    if(auto climate=soil.weather.layout; climate && climate->clock.rate>0) {
        auto startHour=soil.weather.step/Weather::perHour;
        for(int day=1;day<=366 && soil.weather.at(p.x,p.z).frost>.1f;++day) {
            auto tick=std::int64_t((startHour+day*24)*100./climate->clock.rate);
            soil.advanceWeather(tick-soil.environmentTicks);
        }
        std::cout<<"Contact hour "<<soil.weather.step/Weather::perHour
                 <<" frost "<<soil.weather.at(p.x,p.z).frost<<std::endl;
    }
    float base=terrain.ground(p.x,p.z);
    // Check that close cover uses the same placements after eviction.
    auto first=scatterClumps(int(p.x),int(p.z));
    auto second=scatterClumps(int(p.x),int(p.z));
    check(first.size()==second.size(),"Clump count changed after eviction");
    for(size_t i=0;i<first.size();++i) {
        auto& plant=first[i];
        check(plant.base==second[i].base && plant.rotation==second[i].rotation &&
              plant.form==second[i].form,"Unstable clump");
        check(std::abs(plant.base.y-standHeight(plant.base.x,plant.base.z))<.03f,"Detached root");
    }
    auto before=soil.save().size();
    for(int t=0;t<12;++t) {
        soil.submit({p,{0,0,1},.7f,.55f,80000,1,.2f});
        soil.commit();
    }
    auto saved=soil.save();
    auto a=soil.address(p);
    std::cout<<"Address "<<a.first<<" tiles "<<soil.tiles.size()<<" cut "<<base-terrain.ground(p.x,p.z)<<std::endl;
    check(a.first>65535 && soil.tiles.size()>=4 && terrain.ground(p.x,p.z)<base,"No cross-cell depression");
    // Drop every visual page, including traffic overlays. On return both
    // adjoining patches must recover the rut from the simulation alone.
    auto verifyRut=[&](const Soil& state){
        for(int z:{-32,0}) for(int x:{-32,0}) {
            PatchKey k{int(p.x)+x,int(p.z)+z,32};
            auto page=wornPatch(k,compilePatch(k,samplePatch(k)),state);
            bool found=false;
            for(auto& v:page->mesh)
                if(v.pos.x==p.x && v.pos.z==p.z && std::abs(v.pos.y-terrain.ground(p.x,p.z))<.001f)
                    found=true;
            check(found,"Missing corner rut after rebuild");
        }
    };
    verifyRut(soil);
    Soil copy; copy.start(soil.area);
    check(copy.restore(saved) && copy==soil && copy.save()==saved,"Sparse address lost");
    verifyRut(copy);
    auto mark=copy.sample(p);
    if(copy.weather.layout && assets().recoveryHours>1) {
        auto duration=std::int64_t(assets().recoveryHours*Weather::perHour);
        auto weight=[&](auto elapsed){return mark.flattened(copy.weather.step+elapsed,assets().recoveryHours);};
        check(weight(0)>weight(duration/2) && weight(duration/2)>0 && weight(duration)==0,
              "Restored vegetation did not recover");
    }
    std::cout<<"Clumps "<<first.size()<<" last contact hour "<<mark.lastPass<<std::endl;
    std::cout<<"PASS "<<seams<<" edge pairs, "<<soil.tiles.size()<<" edited tiles, "
             <<saved.size()-before<<" edit bytes, peak MiB "<<top::peak_resident_bytes()/1048576<<std::endl;
    return 0;
}
