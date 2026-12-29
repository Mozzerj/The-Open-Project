// Standalone regression and CPU visibility benchmark. Exercise the actual
// World 2 loader, simulation queries and instance lists without a GPU.
#include "../src/range/surface_data.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace top::range;
int main(int argc,char** argv) {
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
        assert(view.rocks && !view.rocks->cells.empty());
        size_t count=0,capacity=0;
        auto terrain=island::surface();
        for(auto& c:view.rocks->cells) {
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
        std::cout<<count<<" instances, "<<view.rocks->cells.size()<<" occupied cells, "<<capacity<<" block bytes\n";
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
        assert(maxTriangles && lenses);
        std::sort(times.begin(),times.end());
        std::cout<<"CPU selection median "<<times[180]<<" p95 "<<times[342]<<" ms, peak "<<maxTriangles
                 <<" triangles "<<maxCalls<<" draws "<<maxBytes<<" instance bytes\n";
    }
}
