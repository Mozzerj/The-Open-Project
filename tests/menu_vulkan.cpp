// Headless Vulkan check for the same loader, lighting and composition used by
// the player. Capture the actual first frame for preview export and art review.
#include "../src/range/client.hpp"
#include "../src/game/ui/menu_playback.hpp"
#include <iostream>
using namespace top::range;
int main(int argc,char** argv) try {
    int w=argc>1 ? std::stoi(argv[1]):960,h=w*9/16;
    int n=argc>2 ? std::stoi(argv[2]):3;
    if(sceneTracks("track('motor',[[0,1],[2,0]])")!=R"({"motor":"0 1 2 0"})")
        throw std::runtime_error("Scene script returned incorrect keys");
    bool stopped=false;
    try { (void)sceneTracks("while(true){}"); } catch(const std::runtime_error&){stopped=true;}
    if(!stopped) throw std::runtime_error("Unbounded script");
    backdrop::Clock clock;
    if(clock.advance(13,true,10)!=3 || clock.advance(2,false,10)!=3)
        throw std::runtime_error("Incorrect playback clock");
    data::Library library("assets/package.json","Mods");
    auto& c=library.catalog;
    backdrop::Definition spec(c,c.lookup("core.winter_track","menu_scene"));
    gpu::Device device;
    device.offscreen=true;
    if(argc>3) {
        spec.tracks["person"]="0 -1 0 -5 0 0 12 -1 0 -9 0 0";
        spec.tracks["light"]="0 1 30 0.9";
    }
    {
        backdrop::Playback cancelled(device,spec,w,h);
        cancelled.loader.request_stop();
        cancelled.loader.join();
        if(cancelled.loaded()) throw std::runtime_error("Cancellation ignored");
    }
    auto start=ProfileClock::now();
    backdrop::Playback live(device,spec,w,h);
    live.loader.join();
    if(!live.loaded()) return 1;
    std::cout<<"Ready ms "<<millisecondsSince(start)<<" trees "<<live.scene->forest->size()<<std::endl;
    for(int i=0;i<n;++i) {
        auto when=ProfileClock::now();
        if(i) live.render(1./30,w,h,true);
        if(!i) {
            auto pixels=live.renderer->capture(w,h);
            std::ofstream file("build/menu.ppm",std::ios::binary);
            file<<"P6\n"<<w<<" "<<h<<"\n255\n";
            for(int y=h-1;y>=0;--y) for(int x=0;x<w;++x)
                file.write(reinterpret_cast<char*>(&pixels[4*(y*w+x)]),3);
        }
        live.renderer->finishPreview();
        auto stats=live.renderer->stats(false);
        std::cout<<"frame "<<i<<" ms "<<millisecondsSince(when)<<" triangles "<<stats.triangles<<" calls "<<stats.calls<<std::endl;
    }
    // Place one opaque label in the upper left of the native UI. The world
    // is bottom-up, while the native sheet starts at the top.
    int mw=w+32,mh=h+18;
    std::vector<Byte> labels(4*mw*mh);
    for(int y=0;y<16;++y) for(int x=0;x<16;++x) {
        int i=4*(y*mw+x);
        labels[i]=labels[i+3]=255;
    }
    live.renderer->menu(mw,mh,labels.data());
    live.renderer->menu(mw,mh,nullptr);
    live.renderer->finishPreview();
    auto screen=live.renderer->captureMenu(mw,mh);
    int i=4*((mh-8)*mw+8);
    if(screen[i]!=255 || screen[i+1] || screen[i+2]) throw std::runtime_error("Menu overlay misplaced");
    if(argc<=3 && n>1) {
        auto cached=live.renderer->capture(w,h);
        live.reuse=false;
        auto begin=ProfileClock::now();
        live.render(0,w,h,true);
        live.renderer->finishPreview();
        std::cout<<"full redraw ms "<<millisecondsSince(begin)<<" triangles "<<live.renderer->stats(false).triangles<<std::endl;
        auto reference=live.renderer->capture(w,h);
        if(reference!=cached) throw std::runtime_error("Cache changed the rendered frame");
        std::cout<<"PASS exact cached pixels\n";
    }
    std::cout<<"PASS live and cached composition\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
