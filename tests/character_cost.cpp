// Developer CPU check for the Northern Sandbox kit, independent of the window and GPU.
// Use the same source on C06 with TOP_C06_BASELINE. Count requested palette bytes
// through SurfaceData's upload callback so driver waits cannot obscure pose cost.
#include "src/range/content.hpp"
#include "src/range/surface_data.hpp"
#include "src/range/player_pose.hpp"
#include "src/range/loose_view.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;

int main() {
    data::Library library("assets/package.json","assets/maps/sandbox/package.json");
    auto& mission=library.missions.at("sandbox.north");
    BindingScope binding(mission.resolve());
    Scene scene(mission.layout);
    mission.prepare(scene);
    auto gpu=std::make_unique<SurfaceData>();
    std::vector<SurfaceData::LitVertex> vertices;
    std::vector<unsigned> indices;
    gpu->packProps(vertices,indices);
    Inventory stock;
    WardrobeCache cache;
    auto kit=infantry::Kit::read(stock,Store::player);
#ifdef TOP_C06_BASELINE
    constexpr int rates[]={0};
#else
    const int rates[]={0,infantry::person().gait.skinRate(90*90)};
#endif
    for(int rate:rates) for(unsigned count:{1,10,50,100,200}) {
        // Each case starts with an empty palette pool, including the second rate.
        gpu->skins.clear();
        std::vector<Dressed> subjects(count);
        std::vector<CharacterMotion> actors(count);
        for(unsigned i=0;i<count;++i) {
            auto& actor=actors[i];
            actor.feet={float(i%10),0,float(i/10)};
            actor.velocity={0,0,-3.6f};
            actor.gait.z=1;
            actor.armed=true;
            actor.stride=float(i%50)*.02f;
        }
        size_t bytes=0,triangles=0;
        auto upload=[&](unsigned,unsigned width,unsigned height,const top::model::Rows*) {
            bytes+=width*height*16;
        };
        unsigned tick=0;
        auto sample=[&] {
            ++tick;
            for(unsigned i=0;i<count;++i) {
                auto& s=subjects[i];
                auto& actor=actors[i];
#ifndef TOP_C06_BASELINE
                if(rate) s.sample={1,i,1,tick*unsigned(rate)/100,rate};
#endif
                s.layers=outfit(kit,stock);
                s.look=cache.resolve(kit,stock,Store::player);
                actor.stride=std::fmod(actor.stride+.02f,1.f);
                s.joints=infantry::worldPose(actor,scene.world,0);
                gpu->drawLayers(gpu->props.back().levels[0],assets().wearer,s.layers,
                    [&](auto part){triangles+=part.count/3;},&s.look);
            }
            gpu->animate(subjects,upload);
        };
        sample();
        bytes=triangles=0;
        std::array<double,61> times;
        for(auto& t:times) {
            auto start=std::chrono::steady_clock::now();
            for(int i=0;i<100;i++) sample();
            t=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/100;
        }
        std::sort(times.begin(),times.end());
        std::cout<<"count="<<count<<" rate="<<rate<<" median_us="<<times[30]<<" p95_us="<<times[57]
                 <<" p99_us="<<times[60]<<" bytes="<<bytes/6100<<" tris="<<triangles/6100/count<<'\n';
        bytes=0;
        gpu->animate(subjects,upload);
        if(bytes) return 1;
    }
}
