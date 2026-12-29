// Standalone regression and CPU visibility benchmark. Exercise the actual
// World 2 loader, simulation queries and instance lists without a GPU.
#include "../src/range/surface_data.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace top::range;
int main(int argc,char** argv) {
    // Truncated and duplicate records must fail before a page is visible.
    for(int count:{1,2}) {
        std::istringstream header(std::to_string(count)+" "+std::to_string(256*count)+" 0.07");
        std::istringstream in(std::string(count==1 ? 259 : 520,0));
        bool rejected=false;
        try { Relief{}.read(header,in,1024); } catch(const std::runtime_error&) { rejected=true; }
        assert(rejected);
    }
    // A sparse tile adds signed centimetres only inside its bounds.
    SoilMap ground;
    ground.half=256;
    ground.columns[0].defined=ground.columns[1].defined=true;
    std::istringstream material("7 13 987654 A B");
    ground.bedRecord(true,material,256);
    std::string data(128*128*5,'!');
    data[0]=33+43;
    data[1]=33+30;
    std::istringstream tile("256 256 "+data);
    ground.bedRecord(false,tile,256);
    assert(ground.erosionAt(0,0)==-1.f && ground.erosionAt(-2,0)==0.f);
    assert(!ground.bedSample(256,0) && ground.bedSample(254,254));
    for(auto bad:{"0 0 short", "256 256 "}) {
        bool failed=false;
        try {
            std::istringstream in(std::string(bad)+data);
            ground.bedRecord(false,in,256);
        } catch(const std::runtime_error&) {failed=true;}
        assert(failed);
    }
    ground.winter={.05f,.25f,.6f};
    std::string retention(128*128,33+45);
    retention[0]=33;
    std::istringstream snow("256 256 "+retention);
    ground.snowTile(snow,256);
    assert(ground.hold(0,0)==0 && ground.hold(1,0)==.5f && ground.hold(-2,0)==1);
    for(auto bad:{std::string("256 256 short"),"256 256 "+retention,"0 0 "+retention}) {
        bool failed=false;
        try {
            std::istringstream in(bad);
            ground.snowTile(in,256);
        } catch(const std::runtime_error&) {failed=true;}
        assert(failed);
    }
    // Reject invalid scan budgets and truncated chains before GPU upload.
    ground.bedPixels.push_back(1);
    ground.ranges={8,20,40};
    for(auto line:{"1024 .8 5 50 95 5 12 .4 .16","2048 .8 5 50 95 5 19 .4 .16 00"}) {
        bool failed=false;
        try {
            std::istringstream input(line);
            std::istringstream shortChain("00");
            ground.bedScan(input,shortChain);
        } catch(const std::runtime_error&) {failed=true;}
        assert(failed && ground.scan.empty());
    }
    // Extra detail has the same diagonal on all four sub-quads. The
    // adjacent 2 m cells never need to adjust their edge samples.
    std::istringstream meta("256 256 64 1.5 -3 2");
    ground.bedLevel(meta,256);
    std::string fine(128*128*3,'M');
    fine[0]+=20;
    std::istringstream extra("256 256 "+fine);
    ground.bedDetail(extra,256);
    ground.pagedBed=true;
    assert(std::abs(ground.centreCut(0,0)-.2f)<.001f);
    assert(ground.centreWeight(1,1)==1 && ground.centreWeight(0,1)==0);
    assert(ground.centreWeight(.5f,1.25f)==.25f);
    assert(ground.centreWeight(.5f,1.75f)==0);
    assert(ground.centreCut(-2,0)==0);
    RockField test;
    std::istringstream shape("123 7 5 1 4 -1 -1 1 -1 1 1 -1 1");
    test.read("rock_shape",shape,512);
    std::istringstream block("0 0 0 0 6 10 4 0 4 0");
    test.read("rock_block",block,512);
    test.finish({});
    auto& b=test.cells.front().blocks.front();
    float a=0,e=12;
    assert(b.clip(test.shapes[0],{0,0,4},{0,1,0},a,e) && a==5 && e==10);
    a=0;e=15;
    assert(!b.clip(test.shapes[0],{4,0,4},{0,1,0},a,e));
    bool rejected=false;
    try {
        std::istringstream bad("0 0 0 0 0 10 3 0 0 0");
        RockField invalid;
        invalid.read("rock_block",bad,512);
    } catch(const std::runtime_error&) {rejected=true;}
    assert(rejected);
    // At sub-zero temperatures only the optional solar term should melt snow.
    auto climate=std::make_shared<WeatherLayout>();
    climate->clock={2028,1,20,12,1};
    climate->side=4;
    climate->mean=-1;
    climate->annual=climate->daily=0;
    climate->solarMelt=.14f;
    climate->initialSnow=240;
    climate->build(512,0,0,[](float,float){return 0.f;},[](float,float){return std::pair{0.f,1.f};});
    Weather day;
    day.begin(climate);
    day.advance();
    assert(day.cells[0].snow<24 && day.cells[0].pond>0);
    climate->clock.hour=0;
    Weather night;
    night.begin(climate);
    night.advance();
    assert(night.cells[0].snow==24);
    for(int arg=1;arg<argc;++arg) {
        auto config=std::make_shared<SessionAssets>();
        config->survey=argv[arg];
        auto bindings=std::make_shared<Bindings>();
        bindings->assets=config;
        BindingScope scope(bindings);
        auto map=std::make_shared<island::Meridia>();
        bindings->survey=map;
        SurfaceData view;
        auto mesh=view.prototypes(std::make_shared<std::vector<Tree>>());
        auto& bed=map->plan.ground;
        if(bed.scanSize) {
            assert(bed.scanSize==1024 || bed.scanSize==2048);
            assert(bed.scan.size()==(bed.scanSize==1024 ? 2796256u : 11184864u));
            assert(bed.scanRange.z>bed.scanRange.y && bed.scanSteps.y<=16);
        }
        if(!bed.strata.empty()) {
            assert(bed.bedStyle>1.05f && bed.bedStyle<1.99f);
            bool seen=false;
            for(auto& [key,samples]:bed.strata) {
                int x=key%1024*256-bed.half-bed.originX;
                int z=key/1024*256-bed.half-bed.originZ;
                for(int i=0;i<128*128;++i) if(samples[i*5+2]>33) {
                    island::Patch patch;
                    patch.mesh.push_back({{float(x+i%128*2),0,float(z+i/128*2)},{1,2.125f,0},20});
                    patch.mesh.resize(3,patch.mesh.front());
                    patch.mesh[1].pos.z+=2;
                    patch.mesh[2].pos.x+=2;
                    view.preparePage({x,z,256},patch,nullptr);
                    auto& out=view.staging.front().source;
                    assert(out.colour.x==bed.bedStyle && out.colour.y==2.125f);
                    assert(out.pattern.z==-1-bed.bedTint && int(out.pattern.y)/16384==samples[i*5+2]-33);
                    seen=true;
                    break;
                }
            }
            assert(seen);
        }
        assert(view.rocks || (bed.pagedBed && !bed.region.empty()));
        size_t count=0,capacity=0;
        auto terrain=island::surface();
        if(auto& w=bed.cliff) {
            island::PatchKey owner{int(std::floor(w->x/32.f))*32,int(std::floor(w->z/32.f))*32,32};
            std::array<std::vector<Vec>,3> seams;
            for(;owner.z<w->z+w->length;owner.z+=32) {
                auto page=island::compilePatch(owner,island::samplePatch(owner));
                assert(page->fallback && !page->fallback->faces[0]);
                for(int level=0;level<3;++level) {
                    auto& face=page->faces[level];
                    assert(face && face->face);
                    view.preparePage({owner.x,owner.z,32,1},*face,nullptr);
                    std::vector<Vec> edge;
                    for(auto& v:face->mesh) {
                        assert(v.pos.x>=w->x && v.pos.x<=w->x+w->run);
                        if(v.pos.z==owner.z && owner.z>w->z)
                            assert(std::find(seams[level].begin(),seams[level].end(),v.pos)!=seams[level].end());
                        if(v.pos.z==owner.z+32) edge.push_back(v.pos);
                    }
                    seams[level]=std::move(edge);
                }
            }
            for(int i=0;i<=w->columns;i+=w->segments) for(int j:{0,w->rows}) {
                Vec p=w->point(i,j);
                assert(p.y==terrain.node(int(p.x),int(p.z)));
            }
            for(int i=0;i<70;++i) {
                Vec p{w->x+w->run*(i+.37f)/70,0,w->z+w->length*(i+.38f)/70};
                float base=terrain.ground(p.x,p.z),top=base;
                terrain.nearby(p,[&](Box box){top=std::max(top,box.hi.y);},0);
                assert(std::abs(island::ray({p.x,top+1,p.z},{0,-1,0},2,0)-1)<.003f);
                assert(std::abs(w->ray({p.x,base-1,p.z},{0,1,0},0,2)-1)<.003f);
            }
            std::cout<<"Cliff contacts and three render levels passed\n";
        }
        bool checked[4]{};
        for(auto& [key,w]:bed.faces) {
            for(int i=0;i<=w->columns;i+=w->segments) for(int j:{0,w->rows}) {
                Vec p=w->point(i,j);
                assert(p.y==terrain.node(int(p.x),int(p.z)));
            }
            for(int i:{0,w->columns}) for(int j=0;j<=w->rows;j+=2*w->rows/w->run) {
                auto p=w->point(i,j);
                assert(p.y==terrain.node(int(p.x),int(p.z)));
            }
            Vec p=w->world({w->x+.473f*w->run,0,w->z+.531f*w->length});
            assert(bed.wallAt(p.x,p.z)==w.get());
            float top=terrain.ground(p.x,p.z);
            terrain.nearby(p,[&](Box box){top=std::max(top,box.hi.y);},0);
            assert(std::abs(island::ray({p.x,top+1,p.z},{0,-1,0},2,0)-1)<.005f);
            if(checked[w->turn]) continue;
            checked[w->turn]=true;
            island::PatchKey owner{int(std::floor(w->x/32.f))*32,int(std::floor(w->z/32.f))*32,32};
            auto page=island::compilePatch(owner,island::samplePatch(owner));
            assert(!page->fallback);
            view.preparePage(owner,*page,nullptr);
            auto corner=w->point(0,0);
            auto matches=[&](const auto& v){return v.source.pos==corner;};
            auto it=std::find_if(view.staging.begin(),view.staging.end(),matches);
            assert(it!=view.staging.end());
            auto pattern=it->source.pattern;
            for(auto& face:page->faces) {
                assert(face && face->face);
                view.preparePage({owner.x,owner.z,32,1},*face,nullptr);
                auto edge=std::find_if(view.staging.begin(),view.staging.end(),matches);
                assert(edge!=view.staging.end() && edge->source.pattern==pattern);
            }
        }
        std::cout<<bed.faces.size()<<" single-page contacts passed\n";
        // Compare selected near-page geometry with physical contact,
        // including new 1 m centres. Check the coarse measurement lookup.
        for(auto& [key,data]:bed.bedDetails) {
            int x=key%1024*256-bed.half-bed.originX;
            int z=key/1024*256-bed.half-bed.originZ;
            for(int i=0;i<128*128;++i) if(data[3*i]!=77) {
                int u=x+2*(i%128),v=z+2*(i/128);
                island::PatchKey near{x+(u-x)/32*32,z+(v-z)/32*32,32};
                auto patch=island::compilePatch(near,island::samplePatch(near));
                bool found=false;
                for(auto& vertex:patch->mesh) {
                    auto p=vertex.pos;
                    if(p.x==u+1 && p.z==v+1 && vertex.material!=39) {
                        assert(std::abs(p.y-terrain.ground(p.x,p.z))<.001f);
                        found=true;
                    }
                }
                assert(found);
                assert(view.preparePage(near,*patch,nullptr));
                break;
            }
        }
        if(view.rocks) for(auto& c:view.rocks->cells) {
            capacity+=c.blocks.capacity()*sizeof(RockBlock);
            for(auto& rock:c.blocks) {
                ++count;
                auto& f=view.rocks->shapes[rock.shape];
                Vec top=rock.point({0,1,0});
                float enter=0,leave=100;
                assert(rock.clip(f,top+Vec{0,2,0},{0,-1,0},enter,leave) && std::abs(enter-2)<.001f);
                bool found=false;
                terrain.nearby(top,[&](Box box){found|=std::abs(box.hi.y-top.y)<.001f;},0);
                assert(found);
                bool inside=false;
                terrain.nearby(top,[&](Box box){inside|=box.hi.y>=top.y-.001f && box.lo.y<=top.y+.001f;});
                assert(inside);
                if(count%100==1) {
                    // Another layer may cover this one. Compare the uppermost
                    // surface at zero radius to an independent downward query.
                    float y=terrain.ground(top.x,top.z);
                    terrain.nearby(top,[&](Box box){y=std::max(y,box.hi.y);},0);
                    assert(std::abs(island::ray({top.x,y+2,top.z},{0,-1,0},5,0)-2)<.002f);
                }
            }
        }
        std::cout<<count<<" instances, "<<(view.rocks ? view.rocks->cells.size() : 0)<<" occupied cells, "<<capacity<<" block bytes\n";
        // Bare seasonal maps have no legacy placement pass. Check the
        // public packed samples instead of calling through an absent field.
        if(!view.rocks) {
            assert(bed.pages.side && !count);
            int refined=0,centres=0;
            for(int j=0;j<bed.pages.side;++j) for(int i=0;i<bed.pages.side;++i) {
                if(!bed.pages.fine(i*32,j*32)) continue;
                ++refined;
                int x=i*32-bed.half-bed.originX,z=j*32-bed.half-bed.originZ;
                if(bed.pageFace(x,z)) continue;
                for(int v=z;v<z+32;v+=2) for(int u=x;u<x+32;u+=2) {
                    auto cut=bed.centreCut(u,v);
                    if(!cut) continue;
                    ++centres;
                    float h=.5f*(terrain.node(u,v)+terrain.node(u+2,v+2))+cut;
                    assert(std::abs(terrain.ground(u+1,v+1)-h)<.001f);
                }
            }
            std::cout<<refined<<" fine pages, "<<centres<<" centres, "<<bed.bedLevels.size()<<" bounds\n";
            continue;
        }
        std::vector<double> times;
        int maxTriangles=0,maxCalls=0,maxBytes=0,lenses=0;
        for(int frame=0;frame<390;++frame) {
            float angle=frame*.037f;
            SurfaceData::View v{{0,frame%2 ? 1200.f : 12.f,-5000},
                {std::sin(angle),0,-std::cos(angle)},{std::cos(angle),0,std::sin(angle)},
                {.6f,.8f,0},1920.f/1080,frame%3 ? 1.f : 4.f,frame%3==0};
            auto start=std::chrono::steady_clock::now();
            for(int i=view.rockStart;i<view.instanceGroups;++i) {
                auto& g=view.groups[i];
                g.visible=0;g.casters={};g.placements.clear();g.lens.clear();
            }
            view.placeRocks(v);
            if(frame>=30) times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
            int tris=0,calls=0,bytes=0;
            for(int i=view.rockStart;i<view.instanceGroups;++i) {
                auto& g=view.groups[i];
                lenses+=g.lens.size();
                for(int j=-2;j<=1;++j) if(g.instances(j)) {
                    ++calls;
                    tris+=g.instances(j)*g.count/3;
                    bytes+=g.instances(j)*sizeof(SurfaceData::Plant);
                }
            }
            maxTriangles=std::max(tris,maxTriangles);
            maxCalls=std::max(calls,maxCalls);
            maxBytes=std::max(bytes,maxBytes);
        }
        assert(count ? maxTriangles && lenses : !maxTriangles && !lenses);
        std::sort(times.begin(),times.end());
        std::cout<<"CPU selection median "<<times[180]<<" p95 "<<times[342]<<" ms, peak "<<maxTriangles
                 <<" triangles "<<maxCalls<<" draws "<<maxBytes<<" instance bytes\n";
    }
}
