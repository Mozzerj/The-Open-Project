// The island suite runs camera routes headlessly and optionally verifies Vulkan buffers.
// Landscape evaluates actual hierarchy demand while Terrain stays authoritative.
#include "../src/range/landscape.hpp"
#include <iostream>
#ifdef TOP_VULKAN
#include "../src/range/vulkan_renderer.hpp"
#include "../src/range/content.hpp"
#endif
using namespace top::range;
using namespace top::range::island;
int main() {
#ifdef TOP_VULKAN
    // Isolated static geometry pass. Settle the hierarchy before uploading,
    // then read back the same view twice to verify its resident buffers.
    data::Library library;
    auto& mission=library.missions.at(library.diagnostic("benchmark"));
    mission.install();
    Scene scene(mission.layout);
    mission.prepare(scene);
    gpu::Device device;
    Renderer renderer(&device,scene.mesh,scene.world.forest);
#endif
    if(relative(Axis::split(-.25),Axis::split(256.25))!=-256.5f ||
       relative({9000000000001LL,.25},{9000000000000LL,255.75})!=.5f)
        throw std::runtime_error("Coordinate drift");
    auto terrain=surface();
    auto& plan=activeMap().plan;
    for(int z=-plan.half;z<plan.half;z+=edge) for(int x=-plan.half;x<plan.half;x+=edge) {
        float a=x-plan.origin.x+128,b=z-plan.origin.z+128;
        if(!terrain.contains(a,b) || !std::isfinite(terrain.ground(a,b))) throw std::runtime_error("Missing cell");
    }
    for(int distance:{5000,10000,15000,25000,0}) {
        auto start=std::chrono::steady_clock::now();
        Landscape land;
        Vec eye{0,850,0},forward=infantry::unit(Vec{0,-.3f,1}),right{-1,0,0};
        auto begin=start;
        int polls=0;
        for(;;) {
            auto& pages=land.update(eye,forward,right,16.f/9,1080/1.24f,float(distance),3);
            if(pages.empty()) throw std::runtime_error("Empty fallback");
            if(!land.waiting()) {
                auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
                auto count=pages.size();
                if(land.update(eye,forward,right,16.f/9,1080/1.24f,float(distance),3).size()!=count)
                    throw std::runtime_error("Unstable page selection");
                std::cout<<"distance="<<distance<<" patches="<<count<<" triangles="<<count*patchVertices/3
                         <<" cold_s="<<elapsed<<std::endl;
#ifdef TOP_VULKAN
                Player observer;
                observer.feet=eye;
                observer.eye=0;
                observer.yaw=infantry::pi;
                observer.pitch=-std::atan(.3f);
                observer.armed=false;
                Score score;
                EffectFrame effects;
                RenderFrame frame{observer,{},score,false,false,0,0,{},{},0,0,effects};
                frame.scenery=&pages;
                renderer.draw(frame,1920,1080);
                auto reference=renderer.capture(1920,1080);
                renderer.draw(frame,1920,1080);
                auto repeat=renderer.capture(1920,1080);
                auto stats=renderer.stats(true);
                if(reference!=repeat || stats.landscapeUpload || stats.landscapeTiles!=count)
                    throw std::runtime_error("Unstable GPU residency");
                std::cout<<"landscape_bytes="<<stats.landscapeBytes<<" draws="<<stats.calls
                         <<" gpu_ms="<<stats.gpuMs<<std::endl;
#endif
                break;
            }
            if(++polls>20000) throw std::runtime_error("Refinement timeout");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        for(int i=0;i<128;++i) {
            eye.z=float(i*256-plan.half-plan.origin.z);
            eye.y=terrain.ground(eye.x,eye.z)+850;
            auto& pages=land.update(eye,{0,-1,0},right,1.8f,870,float(distance),3);
            // Cell ownership includes its minimum and excludes its maximum.
            bool covered=eye.z>=-koivu::radius && eye.z<koivu::radius;
            for(auto& [key,page]:pages) {
                if(key.x<=eye.x && eye.x<key.x+key.width && key.z<=eye.z && eye.z<key.z+key.width)
                    covered=true;
            }
            if(!covered) throw std::runtime_error("Traversal gap at "+std::to_string(eye.z));
        }
    }
}
