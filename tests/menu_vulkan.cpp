// Headless Vulkan check for the same loader, lighting and composition used by
// the player. Capture the actual first frame for preview export and art review.
#include "../src/range/client.hpp"
#include "../src/game/ui/menu_playback.hpp"
#include <iostream>
using namespace top::range;
int main(int argc,char** argv) try {
    int w=argc>1 ? std::stoi(argv[1]):960,h=w*9/16;
    int n=argc>2 ? std::stoi(argv[2]):3;
    backdrop::Clock clock;
    if(clock.advance(13,true,10)!=3 || clock.advance(2,false,10)!=3)
        throw std::runtime_error("Incorrect playback clock");
    data::Library library("assets/package.json","Mods");
    backdrop::Definition spec(library,std::getenv("TOP_SCENE")?std::getenv("TOP_SCENE"):"core.winter_track");
    if(library.missions.contains(spec.id)) throw std::runtime_error("Menu listed in Play");
    {
        // Two adjacent cells with different slopes must agree at both
        // shared corners. Keep this independent of art and camera position.
        SurfaceData test;
        Mesh cells;
        auto quad=[&](Vec a,Vec b,Vec c,Vec d) {
            for(auto p:{a,b,c,a,c,d}) cells.push_back({p,{},13.5f});
        };
        quad({0,0,1},{1,0,1},{1,0,0},{0,0,0});
        quad({1,0,1},{2,1,1},{2,1,0},{1,0,0});
        test.prepare(std::span<const Vertex>(cells));
        auto& v=test.staging;
        if(v[1].normal!=v[6].normal || v[2].normal!=v[11].normal || v[1].normal.x>=0)
            throw std::runtime_error("Track shading split at shared corner");
        EffectFrame fx;
        fx.brightestFlare={{2,10,-5},2,{1,1,1},1};
        fx.lights.push_back(fx.brightestFlare);
        Lighting sky{21};
        sky.finish(fx,{},1,true);
        if(sky.nightCaster.y<=0) throw std::runtime_error("Night shadow missing");
        sky.finish(fx,{},1,false);
        if(sky.nightCaster.y!=0) throw std::runtime_error("Disabled shadows retained");
    }
    gpu::Device device;
    device.offscreen=true;
    bool capture=argc>3 && std::string_view(argv[3])=="capture";
    if(argc>3 && !capture) {
        spec.tracks["person"]="0 -1 0 -5 0 0 12 -1 0 -9 0 0";
        spec.tracks["light"]="0 1 18 0.9";
    }
    {
        auto invalid=spec;
        invalid.tracks["unknown"]="0 1";
        backdrop::Playback failed(device,std::move(invalid),w,h);
        failed.loader.join();
        bool reported=false;
        try { (void)failed.loaded(); }
        catch(const std::exception& e) {
            std::string reason=e.what();
            reported=reason.find("preparing the map")!=reason.npos &&
                     reason.find("Unknown presentation field unknown")!=reason.npos;
        }
        if(!reported) throw std::runtime_error("Lost live mission failure step or reason");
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
        if(i) live.render(1./60,w,h,true);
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
    // Step across the package cues with the same clock used in the shell.
    // Optional captures are development-only and never run in the player.
    if(capture) {
        auto& scene=*live.scene;
        std::cout<<"Rounds "<<scene.events.fired<<" hits "<<scene.state->contacts.total()<<std::endl;
        for(int j=4;j<argc;++j) {
            double t=std::stod(argv[j]);
            auto begin=ProfileClock::now();
            live.render(t-live.clock.elapsed,w,h,true);
            live.renderer->finishPreview();
            auto stats=live.renderer->stats(false);
            std::cout<<argv[j]<<" ms "<<millisecondsSince(begin)<<" triangles "<<stats.triangles<<" calls "<<stats.calls<<std::endl;
            auto pixels=live.renderer->capture(w,h);
            std::ofstream file("build/shot-"+std::to_string(j-4)+".ppm",std::ios::binary);
            file<<"P6\n"<<w<<" "<<h<<"\n255\n";
            for(int y=h-1;y>=0;--y) for(int x=0;x<w;++x)
                file.write(reinterpret_cast<char*>(&pixels[4*(y*w+x)]),3);
        }
    }
    if(argc<=3 && !live.scene->landscape) {
        auto& s=*live.scene;
        BindingScope scope(s.pin);
        auto check=[](bool ok,const char* reason){if(!ok) throw std::runtime_error(reason);};

        auto opening=s.frame(0);
        auto startPose=s.prop().body.pose;
        auto openingRevision=opening.rigidRevision;
        check(s.state->contacts.tick==0 && startPose.o.z>s.view.camera().z && startPose.z.z<0,"Drive spawn");
        auto approach=s.frame(4);
        check(approach.rigidRevision!=openingRevision && s.prop().body.pose!=startPose &&
              approach.lamps.count==1 && approach.fx.lights.size()==2 && s.prop().rpm>0,"Moving vehicle and lamps");
        auto lit=s.frame(6);
        check(lit.lighting.nightCaster.y>0 && lit.fx.brightestFlare.intensity>0,"Night flare");
        auto strike=s.frame(8.19f);
        check(!strike.fx.bursts.empty(),"No armour sparks");
        auto stopped=s.prop().body.pose;
        auto wheel=s.prop().wheels.front().pose;
        check(stopped.o.z<-10 && s.state->cameraHost->vehicles[0].brake>0 && s.spec.art.track->edge(stopped.o.x,stopped.o.z)<.5f,"Brake in ruts");
        auto moving=s.frame(12);
        check(moving.rigidRevision!=strike.rigidRevision && s.prop().body.pose.o.z>stopped.o.z && s.prop().wheels.front().pose!=wheel,"Reverse");
        auto end=s.frame(19);
        check(s.prop().body.pose.o.z>5 && s.prop().body.pose.z.z<0 && !end.lamps.count && end.fx.lights.empty() && end.fx.bursts.empty(),"Loop cleanup");
        check(s.events.fired==11 && s.state->contacts.total()>0,"Missing live shots");
        s.frame(8.19f);
        auto still=s.frame(0,false);
        check(s.prop().body.pose==stopped && s.prop().wheels.front().pose==wheel && still.lighting.nightCaster.y>0,"Paused preview");
        Mixer audio;
        s.events.play(audio,s.view,7.6f,true);
        s.events.play(audio,s.view,7.91f,true);
        Mixer::Block samples{};
        bool stereo=false;
        for(int i=0;i<30;++i) {
            audio.mix(s.view,samples);
            for(int j=0;j<Mixer::frames;++j) stereo|=samples[2*j]!=samples[2*j+1];
        }
        check(stereo && !audio.droppedVoices(),"Spatial event audio");
        s.frame(float(live.clock.elapsed));
        std::cout<<"PASS approach, flare, bursts, retreat, loop, motion off and stereo cues\n";
    }
    // Place one opaque label in the upper left of the native UI. The world
    // is bottom-up, while the native sheet starts at the top.
    int mw=w+32,mh=std::max(66,h+18);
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
    // Hover can present several sheets between two world draws. Every
    // exposed pixel must still match the original scene after each upload.
    for(int row:{1,2,1,0}) {
        std::fill(labels.begin(),labels.end(),0);
        for(int y=row*24;y<row*24+16;++y) for(int x=0;x<16;++x) {
            int at=4*(y*mw+x);
            labels[at]=labels[at+3]=255;
        }
        live.renderer->menu(mw,mh,labels.data());
        live.renderer->finishPreview();
        auto changed=live.renderer->captureMenu(mw,mh);
        int marker=4*((mh-8-row*24)*mw+8);
        if(changed[marker]!=255 || changed[marker+1] || changed[marker+2])
            throw std::runtime_error("Highlight failed to move");
        for(int y=0;y<mh;++y) {
            int start=4*(y*mw+(row && y>=mh-66?18:0));
            if(!std::equal(screen.begin()+start,screen.begin()+4*(y+1)*mw,changed.begin()+start))
                throw std::runtime_error("Hover changed the background");
        }
    }
    std::cout<<"PASS repeated highlight changes preserve background\n";
    if(argc<=3 && n>1 && !live.scene->landscape) {
        auto cached=live.renderer->capture(w,h);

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
