// The graphics suite uses this to verify both rendering backends.
// It renders controlled scenes and checks pixels and geometry with the chosen backend.
// Linux offscreen test shared by Vulkan and OpenGL. No display server required.
#include "../src/range/client.hpp"
#include "../src/range/lighting_probe.hpp"
#include <fstream>
#include <string_view>
#include "../src/range/scene.hpp"
#include "acceptance/material_probe.hpp"
#include "acceptance/rigid_panel.hpp"
#ifndef TOP_VULKAN
extern "C" {
void* eglGetDisplay(void*);
unsigned eglInitialize(void*,int*,int*);
unsigned eglBindAPI(unsigned);
unsigned eglChooseConfig(void*,const int*,void**,int,int*);
void* eglCreatePbufferSurface(void*,void*,const int*);
void* eglCreateContext(void*,void*,void*,const int*);
unsigned eglMakeCurrent(void*,void*,void*,void*);
void (*eglGetProcAddress(const char*))();
unsigned eglDestroyContext(void*,void*);
unsigned eglDestroySurface(void*,void*);
unsigned eglTerminate(void*);
}
#endif
#define CHECK(e) do { if (!(e)) throw std::runtime_error(#e); } while(false)
using namespace top::range;
#ifndef TOP_VULKAN
// Fail after the buffers and textures have been allocated. A second
// renderer must be able to use the same context after unwinding.
void checkFailedBake() {
    using Proc=decltype(eglGetProcAddress(""));
    static int releases=0;
    auto resolve=[](std::string_view name) -> Proc {
        if(name=="glCheckFramebufferStatus")
            return reinterpret_cast<Proc>(+[](UInt){return 0u;});
        if(name=="glDeleteProgram")
            return reinterpret_cast<Proc>(+[](UInt id) {
                reinterpret_cast<void(*)(UInt)>(eglGetProcAddress("glDeleteProgram"))(id);
                ++releases;
            });
        return eglGetProcAddress(name.data());
    };
    try {
        Renderer failed(resolve,Mesh{});
    } catch(const std::runtime_error& error) {
        CHECK(std::string_view(error.what())=="Shadow framebuffer incomplete");
        CHECK(releases==1);
        return;
    }
    throw std::runtime_error("Expected framebuffer failure");
}
#endif
int main(int argc,char** argv) try {
    constexpr int w=1280,h=720;
#ifdef TOP_VULKAN
    bool canPresent=false;
    for(const auto& ext:vk::enumerateInstanceExtensionProperties())
        canPresent|=std::string_view(ext.extensionName.data())==VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME;
    if(canPresent) {
        gpu::Device display(true);
        Scene grid(Scene::Layout::grid);
        Presentation window(&display,grid.world,grid.collision,grid.mesh);
        for(int width:{640,640,640,640,800,800,640}) {
            window.draw({},width,360);
            window.present(width,360,0,0);
        }
        window.draw({},1920,1080);
        window.present(800,600,0,75);
        using Mode=gpu::Device::Mode;
        for(auto mode:{Mode::eFifo,Mode::eMailbox,Mode::eImmediate,Mode::eFifo}) {
            display.select(mode);
            CHECK(display.mode==(display.supports(mode) ? mode : Mode::eFifo));
            for(int i=0;i<6;++i) {
                workStats={};
                workStats.frame=uint64_t(i+1);
                display.offscreen=i==3 || i==4;
                window.draw({},320,180);
                window.present(320,180,0,0);
                CHECK(workStats.submitted && workStats.presented!=display.offscreen);
                if(i>=2 && window.stats().gpuMs>=0) CHECK(workStats.gpuFrame==uint64_t(i-1));
            }
        }
        std::cout<<"PASS Vulkan headless present, resize and scaled 1080p"<<std::endl;
    } else std::cout<<"SKIP VK_EXT_headless_surface unavailable"<<std::endl;
    gpu::Device device;
    auto backend=&device;
#else
    constexpr int end=0x3038;
    void* d=eglGetDisplay(nullptr);
    CHECK(d && eglInitialize(d,nullptr,nullptr));
    CHECK(eglBindAPI(0x30A2));
    int config[]{0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3025,24,end};
    int count=0;
    void* cfg=nullptr;
    CHECK(eglChooseConfig(d,config,&cfg,1,&count) && count);
    int dims[]{0x3057,w,0x3056,h,end};
    auto surface=eglCreatePbufferSurface(d,cfg,dims);
    auto context=eglCreateContext(d,cfg,nullptr,nullptr);
    CHECK(context && surface && eglMakeCurrent(d,surface,surface,context));
    checkFailedBake();
    auto backend=eglGetProcAddress;
#endif
    CHECK(lightingProbe(backend));
    materialProbe(backend);
    rigidPanelProbe(backend);
    {
        // A sharp fold at x=4 must shade continuously in both index modes.
        Mesh m;
        auto quad=[&](Vec a,Vec b,Vec c,Vec d,float material){
            for(Vec p:{a,c,b,a,d,c}) m.push_back({p,{},material});
        };
        quad({2,0,2},{4,-1,2},{4,-1,4},{2,0,4},21);
        quad({4,-1,2},{6,0,2},{6,0,4},{4,-1,4},22);
        quad({0,0,2},{2,0,2},{2,0,4},{0,0,4},21);
        SurfaceData data;
        island::Boundary boundary{};
        boundary.side[2][1]={.25f,0};
        for(int stride:{4,6}) {
            data.prepare(std::span<const Vertex>(m));
            CHECK(data.staging[0].normal.x>.4f);
            if(stride==4) {
                for(int i=0;i<3;++i) for(int j=0;j<4;++j)
                    data.staging[4*i+j]=data.staging[6*i+(j==3 ? 4 : j)];
                data.staging.resize(12);
            }
            data.smoothGround({0,0,32},boundary,nullptr,stride);
            CHECK(data.staging[2].normal.y>.999f && data.staging[stride].normal.y>.999f);
            CHECK(std::abs(data.staging[2*stride].normal.x-.2425356f)<.0001f);
        }
    }
    {
        // Isolate the two beams from moving meshes and sun shadows.
        Scene floor(Scene::Empty{});
        floor.quad({-50,0,-50},{50,0,-50},{50,0,50},{-50,0,50},{.55f,.55f,.55f});
        Renderer lights(backend,floor.mesh);
        Player observer;
        observer.pitch=-.3f;
        Score score;
        EffectFrame fx;
        Truck a,b;
        a.body.pose.o={-4,.7f,22};
        b.body.pose.o={4,.7f,22};
        a.body.pose=a.body.pose.turn(infantry::pi);
        b.body.pose=b.body.pose.turn(infantry::pi);
        auto sample=[&](bool one,bool two,Moon moon={},Lighting sky={0}) {
            a.running=one;
            b.running=two;
            RenderFrame view{observer,{},score,false,false,0,-1,{},{},1,0,fx,sky};
            view.lighting.moon=moon;
            view.lamps.add(a);
            view.lamps.add(b);
            lights.draw(view,640,360);
            return lights.capture(640,360);
        };
        auto off=sample(false,false),first=sample(true,false),second=sample(false,true),both=sample(true,true);
        Climate baltic;
        baltic.latitude=60.2f;
        baltic.longitude=20.4f;
        baltic.clock={2028,1,11,21,1};
        auto full=Moon::sample(baltic,0,0,0);
        auto cloud=Moon::sample(baltic,0,0,1);
        CHECK(full.light>.7f && cloud.light<.05f);
        CHECK(Moon::sample(baltic,1,0,0).direction!=full.direction);
        CHECK(Moon::sample(baltic,24,0,0).direction!=full.direction);
        auto moonlit=sample(false,false,full);
        baltic.clock.day=18;
        auto down=Moon::sample(baltic,0,0,0);
        CHECK(down.direction.y<0 && !down.light && !down.disc);
        CHECK(off==sample(false,false,down));
        baltic.clock.day=26;
        CHECK(!Moon::sample(baltic,0,0,0).light);
        // Probe the floor away from HUD, sights and the horizon.
        int bright=0;
        for(int y=140;y<220;++y) for(int x=200;x<280;++x) {
            auto i=4*(y*640+x);
            if(moonlit[i]>off[i]+10) ++bright;
            CHECK(!off[i] && !off[i+1] && !off[i+2]);
        }
        CHECK(bright>5000);
        int leftGain=0,rightGain=0;
        for(size_t i=0;i<off.size();i+=4) {
            if(both[i]>second[i]+10 && first[i]>off[i]+10) ++leftGain;
            if(both[i]>first[i]+10 && second[i]>off[i]+10) ++rightGain;
        }
        CHECK(leftGain>100 && rightGain>100);
        // Move only the weather query across a cell boundary. No moon, haze
        // or camera motion can hide a gain change on the same two lamps.
        auto layout=std::make_shared<WeatherLayout>();
        layout->side=2;
        layout->clock={2028,1,26,0,1};
        layout->moonGain=0;
        layout->fronts.push_back({-50,50,1,0,100,0,0,0,0});
        layout->build(100,0,0,[](float,float){return 0.f;},
                      [](float,float){return std::pair{0.f,1.f};});
        Weather weather;
        weather.begin(layout);
        auto across=[&](float x) {
            Lighting sky{0};
            sky.environment(&weather,{x,0,50},{});
            sky.finish(fx,{},1,false);
            return sky;
        };
        auto west=across(-.002f),east=across(.002f);
        auto dark=sample(false,false,{},west),lit=sample(true,true,{},west);
        auto other=sample(true,true,{},east);
        std::cout<<"Weather boundary gains "<<west.exposure<<" / "<<east.exposure
                 <<" lamp match="<<(lit==other)<<" dark match="<<(dark==off)<<std::endl;
        CHECK(dark==off && lit==both && other==both);
        CHECK(west.exposure==1 && east.exposure==1);
        CHECK(std::abs(west.front-east.front)<.0001f && std::abs(west.front-.5625f)<.0001f);
        // Advance the front by 36 metres, then repeat the same paused tick.
        Lighting moving{12},paused{12};
        auto flow=moving.environment(&weather,{0,0,50},{},1);
        CHECK(flow==paused.environment(&weather,{0,0,50},{},1));
        CHECK(moving.front==paused.front && moving.front>.95f && moving.exposure==1);
        auto open=Lighting{}.daylight(.6f);
        auto covered=moving.daylight(.6f);
        CHECK(open[3]==0 && covered[3]==moving.front && covered[0]<open[0]*.2f);
        CHECK(moving.daylight(-.1f)[0]==0);

        // A distant flare can own the cascades without reaching this floor.
        // Check actual receiver pixels during takeover and on release.
        Lighting takeover{0};
        fx.brightestFlare={{100,80,-100},2,{1,1,1},1};
        fx.lights.push_back(fx.brightestFlare);
        takeover.finish(fx,observer.camera(),1,true);
        CHECK(takeover.nightCaster.y>0);
        auto borrowed=sample(false,false,full,takeover);
        fx.lights.clear();
        fx.brightestFlare={};
        takeover.finish(fx,observer.camera(),1,true);
        CHECK(takeover.nightCaster.y==0 && sample(false,false,full,takeover)==moonlit);
        for(int y=140;y<220;++y) for(int x=200;x<280;++x) {
            auto i=4*(y*640+x);
            CHECK(std::abs(int(borrowed[i])-moonlit[i])<=1);
        }
        // A clod in an unlit yard needs a light source. A spark emits its own.
        auto at=observer.camera()+observer.gaze()*2.f;
        fx.particles.push_back({at,{},{},{.1f,.1f,1},{4,0,0}});
        CHECK(sample(false,false)==off);
        fx.particles[0].style.x=6;
        CHECK(sample(false,false)!=off);
        fx.particles.clear();
        std::cout<<"PASS fixed exposure, moving front, lamp isolation, debris and flare handover"<<std::endl;
#ifdef TOP_VULKAN
        // Hold terrain and casters fixed to isolate each cache. The camera
        // moves far enough to change only the near sun projection.
        RenderFrame test{observer,{},score,false,false,0,-1,{},{},1,0,fx,{0}};
        auto render=[&] {
            resetWorkStats();
            lights.draw(test,320,180);
            lights.capture(320,180);
        };
        render();
        CHECK(!workStats.shadowLayers);
        test.lighting.moon=full;
        render();
        CHECK(workStats.shadowLayers==1);
        render();
        CHECK(!workStats.shadowLayers);
        // At midnight neither cascade is sampled without a light. Exercise light arrival,
        // reuse, departure and the return to normal daylight independently.
        test.lighting.nightCaster=infantry::unit(Vec{1,2,-3});
        render();
        CHECK(workStats.shadowLayers==2);
        render();
        CHECK(!workStats.shadowLayers);
        test.lighting.nightCaster={};
        render();
        CHECK(workStats.shadowLayers==1);
        test.lighting.moon={};
        ++test.actorRevision;
        render();
        CHECK(!workStats.shadowLayers);
        test.lighting.hour=12;
        render();
        CHECK(workStats.shadowLayers==2);
        auto initial=SurfaceData::regions(observer.camera(),test.lighting.sunlight());
        auto start=observer.feet;
        for(int n=1;n<=100;++n) {
            observer.feet.x=start.x+n*.001f;
            auto maps=SurfaceData::regions(observer.camera(),test.lighting.sunlight());
            if(maps[0]!=initial[0] && maps[1]==initial[1]) break;
        }
        render();
        CHECK(workStats.shadowLayers==1);
        std::array<RigidDraw,3> parts{{{&floor.mesh,{}},{&floor.mesh,{}},{&floor.mesh,{}}}};
        test.rigid=parts;
        ++test.rigidRevision;
        render();
        CHECK(workStats.rigidBytes==3*sizeof(ParticleSprite) && workStats.shadowLayers==2);
        parts[1].pose.o.y+=.1f;
        ++test.rigidRevision;
        render();
        CHECK(workStats.rigidBytes==sizeof(ParticleSprite) && workStats.shadowLayers==2);
        ++test.rigidRevision;
        render();
        CHECK(!workStats.rigidBytes && !workStats.shadowLayers);
        test.rigid={};
        ++test.rigidRevision;
        render();
        CHECK(!workStats.rigidBytes && workStats.shadowLayers==2);
        std::cout<<"PASS independent cascades and partial rigid transfers"<<std::endl;
#endif
        std::cout<<"PASS two independent headlight pairs "<<leftGain<<" / "<<rightGain<<std::endl;
    }
    {
        // A camera turn may cull visible batches but must retain nearby casters.
        SurfaceData data;
        auto stand=std::make_shared<std::vector<Tree>>();
        for(float z:{-4.f,-16.f,-35.f,-85.f,-185.f,70.f,-410.f})
            stand->push_back({{0,0,z},1,0,0});
        data.prototypes(stand);
        data.place({0,2,0},{0,0,-1},{1,0,0},1.8f,Lighting{}.sunlight());
        for(int i=0;i<=cardLevel;++i) CHECK(data.groups[i*variants].visible==1);
        for(int s=0;s<4;++s) {
            int previous=8001;
            for(int level=0;level<=cardLevel;++level) {
                int index=level==cardLevel ? cardStart+s : level*variants+std::min(s*5,13);
                CHECK(groupSpecies(index)==s);
                int triangles=data.groups[index].count/3;
                CHECK(triangles>0 && triangles<previous);
                previous=triangles;
            }
        }
        CHECK(SurfaceData::treeDetail(20*20,15,1)<SurfaceData::treeDetail(20*20,3,1));
        CHECK(SurfaceData::treeDetail(80*80,15,4)==SurfaceData::treeDetail(20*20,15,1));
        CHECK(SurfaceData::treeDetail(350*350,15,1)==cardLevel);
        auto shadows=[&](){
            std::vector<SurfaceData::Plant> result;
            for(auto& g:data.groups) {
                CHECK(int(g.placements.size())==g.visible+g.casters[0]+g.casters[1]);
                for(int layer=0;layer<2;++layer) {
                    auto start=g.placements.begin()+g.offset(layer);
                    result.insert(result.end(),start,start+g.instances(layer));
                }
            }
            return result;
        };
        auto original=shadows();
        CHECK(std::any_of(original.begin(),original.end(),[](auto& p){return p.point.z==70.f;}));
        data.place({0,2,0},{0,0,1},{-1,0,0},1.8f,Lighting{}.sunlight());
        CHECK(data.groups[3*variants].visible==1 && shadows()==original);
        data.place({0,2,0},{0,0,1},{-1,0,0},1.8f,Lighting{}.sunlight(),4);
        CHECK(data.groups[variants].visible==1 && shadows()==original);
        auto maps=SurfaceData::treePixels();
        for(int layer:{2,4}) {
            int offset=0;
            for(int side=256;side>=16;side/=2) {
                int opaque=0;
                for(int i=0;i<side*side;++i)
                    opaque+=maps.at(offset+4*(side*side*layer+i)+3)>=128;
                CHECK(opaque>side*side*.19f && opaque<side*side*.39f);
                offset+=side*side*4*SurfaceData::treeLayers;
            }
        }
        std::cout<<"PASS foliage cutout coverage, distance detail and off-camera casters"<<std::endl;
    }
    {
        // Two trunks share one distant crown outside the normal detail
        // radius. Only the lens should replace that crown with both trunks.
        auto files=std::make_shared<SessionAssets>(assets());
        files->canopyRange=2000;
        files->canopyGroup=16;
        files->regional=false;
        auto config=std::make_shared<Bindings>();
        config->assets=files;
        BindingScope scope(config);
        auto trees=std::make_shared<std::vector<Tree>>();
        for(float z:{-500.f,-502.f}) trees->push_back({{0,0,z},1,0,0});
        SurfaceData data;
        data.prototypes(trees);
        data.place({0,2,0},{0,0,-1},{1,0,0},1.8f,Lighting{}.sunlight());
        auto main=data.groups[cardStart].placements;
        CHECK(main.size()==1);
        data.place({0,2,0},{0,0,-1},{1,0,0},1.8f,Lighting{}.sunlight(),4,true);
        size_t visible=0,lens=0;
        for(auto& g:data.groups) {visible+=g.visible;lens+=g.lens.size();}
        CHECK(visible==1 && lens==2 && data.groups[cardStart].placements==main);
    }
    {
        auto files=std::make_shared<SessionAssets>(assets());
        files->canopyRange=10000;
        auto config=std::make_shared<Bindings>();
        config->assets=files;
        BindingScope scope(config);
        Scene sector(Scene::Layout::island);
        Simulation sim(sector.world,sector.collision,Capture::diagnostic);
        Presentation demo(backend,sector.world,sector.collision,sector.mesh);
        auto player=sim.player();
        auto frame=[&](float yaw) {
            player.yaw=yaw;
            demo.draw(player,480,270,false,{}, {},false,{},false,{},nullptr,nullptr,{},
                      sim.vehicle(),&sim.soil(),{16.5f});
            return demo.capture(480,270);
        };
        player.feet={0,sim.soil().ground(0,-139),-139};
        player.eye=.28f;
        player.pitch=-.23f;
        // Compare the same residency state. A cold parent patch is allowed
        // to refine between captures independently of camera movement.
        auto settled=[&](float yaw){
            auto image=frame(yaw);
            for(int i=0;i<24 && demo.stats().pendingTiles;++i) image=frame(yaw);
            CHECK(demo.stats().landscapeTiles>0 && !demo.stats().pendingTiles);
            return image;
        };
        auto close=settled(3.14f);
        CHECK(close!=frame(2.8f) && settled(3.14f)==close);
        player.eye=1.68f;
        player.feet={koivu::channel(0)-12,0,0};
        player.feet.y=sector.world.terrain.ground(player.feet.x,0);
        CHECK(frame(1.57f)!=close);
        player.feet={0,850,0};
        player.pitch=-.3f;
        auto far=settled(3.14159f);
        CHECK(far!=close && demo.stats().landscapeBytes>0);
        CHECK(frame(3.14159f)==far && demo.stats().landscapeUpload==0);
        std::cout<<"PASS Koivu close relief, camera return, stream bank and resident horizon"<<std::endl;
    }
    {
        Scene s(Scene::Layout::finland);
        Simulation sim(s.world,s.collision,Capture::diagnostic);
        Presentation demo(backend,s.world,s.collision,s.mesh);
        auto sample=[&](float hour) {
            demo.draw(sim.player(),640,360,false,{}, {},false,{},false,{},nullptr,nullptr,{},
                      sim.vehicle(),&sim.soil(),{hour});
            return demo.capture(640,360);
        };
        Soil edited=sim.soil();
        Vec contact{1.2f,0,-144};
        edited.submit({contact,{0,0,1},.31f,.35f,18000,2,.15f});
        edited.commit();
        auto snapshot=edited.save();
        SoilView detail;
        auto size=[&](Vec at){
            detail.update(&edited,at);
            std::size_t n=0;
            for(auto& tile:detail.sections) n+=tile.mesh.size();
            return n;
        };
        auto fine=size(contact);
        CHECK(size({0,1,0})<fine && size(contact)==fine && edited.save()==snapshot);
        auto generation=detail.generation;
        CHECK(!detail.update(&edited,contact) && detail.generation==generation);
        auto startView=sample(16.5f);
#ifdef TOP_VULKAN
        workStats={};
        CHECK(sample(16.5f)==startView && !workStats.sections && !workStats.soilBytes);
        demo.draw(sim.player(),640,360,false,{}, {},false,{},false,{},nullptr,nullptr,{},
                  sim.vehicle(),&edited,{16.5f});
        (void)demo.capture(640,360);
        CHECK(workStats.sections==edited.changed.size() && workStats.soilBytes>0);
        CHECK(sample(16.5f)==startView);
#endif
        auto stats=demo.stats(true);
        CHECK(stats.calls>0 && stats.triangles>0 && stats.trees>0);
        Meter meter;
        meter.update({"Frame 16.67 ms","GPU"});
        demo.draw(sim.player(),640,360,false,{}, {},false,{},false,{},nullptr,nullptr,{},
                  sim.vehicle(),&sim.soil(),{16.5f});
        demo.meter(meter);
        CHECK(demo.capture(640,360)!=startView);
        auto dusk=sample(18.5f);
        CHECK(startView!=dusk && sample(16.5f)==startView);
        std::cout<<"PASS Finland instanced forest and repeatable sunset"<<std::endl;
    }
    {
        Scene scene;
        // A flat unoccluded surface should never shadow itself. Keep a real
        // blocker at the left so disabling shadows cannot satisfy the test.
        {
            Scene floor(Scene::Empty{});
            floor.quad({-50,0,-50},{50,0,-50},{50,0,50},{-50,0,50},{.65f,.65f,.65f});
            floor.box(-2.15f,0,18.55f,.5f,1.2f,.5f,0x999999);
            Presentation plane(backend,floor.world,floor.collision,floor.mesh);
            Player observer;
            observer.pitch=-1.45f;
            plane.draw(observer,w,h,true,{}, {},false,{},false);
            const auto pixels=plane.capture(w,h);
            int brightest=0,darkest=255,shadow=255;
            for(int y=160;y<560;++y) for(int x=160;x<1120;++x) {
                int red=pixels[4*(x+y*w)];
                if (x<500) shadow=std::min(red,shadow);
                if (x<660) continue;
                brightest=std::max(red,brightest);
                darkest=std::min(red,darkest);
            }
            std::cout<<"Flat ground red="<<darkest<<".."<<brightest<<" shadow="<<shadow<<std::endl;
            CHECK(brightest-darkest<=9 && darkest-shadow>30);
        }
        {
            // The material under a projected case must stay the grid. Move
            // the case off the sample so a bright patch cannot pass as shade.
            Scene floor(Scene::Empty{});
            floor.quad({-50,0,-50},{50,0,-50},{50,0,50},{-50,0,50},{.4f,.45f,.5f},16);
            Presentation grid(backend,floor.world,floor.collision,floor.mesh);
            Player observer;
            observer.pitch=-1.49f;
            PhysicalObject box{{-.64f,.35f,18.18f},{.22f,.35f,.24f}};
            auto image=[&](ObjectView objects) {
                grid.draw(observer,w,h,true,{}, {},false,{},false,{},nullptr,nullptr,objects);
                return grid.capture(w,h);
            };
            auto lit=image({});
            auto shaded=image({&box,1});
            int dark=0;
            for(int y=h/2-40;y<h/2+40;++y) for(int x=w/2-30;x<w/2+30;++x) {
                int k=4*(x+y*w);
                CHECK(shaded[k]<=lit[k]+2 && shaded[k]>48);
                if(shaded[k]+15<lit[k]) ++dark;
            }
            CHECK(dark>1200 && image({})==lit);
        }
        const auto& geometry=scene.collision;
        Presentation render(backend,scene.world,scene.collision,scene.mesh);
        Player p;
        render.draw(p,w,h);
        auto first=render.capture(w,h);
        auto save=[&](const char* path,const auto& pixels) {
            std::ofstream image(path,std::ios::binary);
            image<<"P6\n"<<w<<' '<<h<<"\n255\n";
            for(int y=h-1;y>=0;--y) for(int x=0;x<w;++x)
                image.write(reinterpret_cast<const char*>(&pixels[4*(x+y*w)]),3);
            CHECK(image.good());
        };
        if (argc>=2) save(argv[1],first);
        auto advanceActors=[&](infantry::Actors& cast,int ticks) {
            Player stationary;
            for(int i=0;i<ticks;++i) CHECK(cast.tick(scene.world,stationary,{}));
        };
        {
            infantry::Actors cast;
            auto head=cast.view().bodies[1].joints.head;
            Vec origin=head.point({0,.02f,1}),dir=head.z*(-1);
            auto hit=cast.view().trace(origin,dir,2);
            CHECK(hit && cast.record(hit,origin+dir*hit.distance,dir*420)==infantry::guardId);
            Player camera;
            camera.feet={1.44f,0,14.95f};
            camera.pitch=-.61f;
            camera.yaw=.53f;
            auto capture=[&](int tick,int index) {
                advanceActors(cast,tick);
                render.draw(camera,w,h,true,{}, {},false,cast.view(),false);
                auto image=render.capture(w,h);
                if(argc>index) save(argv[index],image);
                return image;
            };
            auto falling=capture(35,45);
            auto down=capture(160,46);
            CHECK(falling!=down && cast.condition(infantry::guardId).fall.settled);
            CHECK(cast.view().bodies[1].subject==Subject::dead);
        }
        auto actors=[&](Player camera,int tick,int index) {
            infantry::Actors soldiers;
            advanceActors(soldiers,tick);
            render.draw(camera,w,h,true,{}, {},false,soldiers.view());
            auto frame=render.capture(w,h);
            if (index && argc>index) save(argv[index],frame);
            return frame;
        };
        auto depot=actors(Player{},310,14);
        CHECK(depot!=first);
        Player visitor;
        visitor.feet={1.2f,0,15.25f};
        visitor.pitch=-.32f;
        visitor.yaw=.59f;
        auto standing=actors(visitor,30,15);
        auto crouched=actors(visitor,430,16);
        CHECK(standing!=crouched && actors(visitor,30,0)==standing);
        infantry::Actors physical;
        advanceActors(physical,30);
        auto drawSoldiers=[&] {
            render.draw(visitor,w,h,true,{}, {},false,physical.view());
            return render.capture(w,h);
        };
        CHECK(drawSoldiers()==standing);
        CHECK(physical.record({0,physical.handle(infantry::guardId),infantry::Region::gear},
                              {2.3f,1.25f,13.6f},{0,0,-420})==infantry::guardId);
        CHECK(drawSoldiers()==standing);
        advanceActors(physical,9);
        auto reacted=drawSoldiers();
        CHECK(reacted!=standing);
        CHECK(reacted!=actors(visitor,39,0));
        physical.active=false;
        render.draw(visitor,w,h);
        auto clearRoad=render.capture(w,h);
        CHECK(clearRoad==drawSoldiers());
        visitor.feet={-.58f,0,11.95f};
        visitor.yaw=-.91f;
        auto walker=actors(visitor,375,17);
        CHECK(walker==actors(visitor,1975,0));
        CHECK(walker!=actors(visitor,402,0));
        render.draw(Player{},w,h);
        CHECK(first==render.capture(w,h));
        Player scout;
        scout.yaw=std::atan2(7.f,23.f);
        scout.pitch=.237f;
        scout.observing=true;
        render.draw(scout,w,h,false);
        auto view=render.capture(w,h);
        if (argc>=3) save(argv[2],view);
        CHECK(view[0]<10 && view[4*(w/2+w*h/2)]>10);
        int lit=0;
        for(int y=119;y<141;++y) for(int x=540;x<740;++x) {
            auto index=4*(x+y*w);
            if(view[index]>240 && view[index+1]>140 && view[index+2]<80) ++lit;
        }
        CHECK(lit>250);
        scout.observing=false;
        render.draw(scout,w,h);
        auto wide=render.capture(w,h);
        scout.observing=true;
        render.draw(scout,w,h);
        auto pip=render.capture(w,h);
        if (argc>=4) save(argv[3],pip);
        CHECK(pip!=wide && pip!=view);
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
            float r2=length2(x+.5f-w/2,y+.5f-h/2);
            for(int channel=0;channel<3;++channel) {
                auto i=4*(x+y*w)+channel;
                if(r2>315*315) CHECK(pip[i]==wide[i]);
                if(r2<80*80 && std::abs(x-w/2)>12 && std::abs(y-h/2)>12)
                    CHECK(pip[i]==view[i]);
            }
        }
        Player inside;
        inside.feet={-14,0,-7};
        inside.pitch=.2f;
        render.draw(inside,w,h);
        auto shed=render.capture(w,h);
        CHECK(shed!=first && shed!=wide);
        if (argc>=5) save(argv[4],shed);
        // Lean past the depot container, then release without moving.
        Player peek;
        peek.feet={-4.65f,0,11};
        peek.pitch=0;
        render.draw(peek,w,h);
        auto blocked=render.capture(w,h);
        for(int i=0;i<20;++i) CHECK(scene.world.tick(peek,{leanRight}));
        render.draw(peek,w,h);
        auto open=render.capture(w,h);
        auto centre=4*(w/2+w*h/2);
        CHECK(blocked[centre]>blocked[centre+1] && open[centre]!=blocked[centre]);
        for(int i=0;i<20;++i) CHECK(scene.world.tick(peek,{}));
        render.draw(peek,w,h);
        CHECK(blocked==render.capture(w,h));
        Player crawl;
        crawl.feet={-12,0,10};
        for(int i=0;i<40;++i) CHECK(scene.world.tick(crawl,{prone}));
        render.draw(crawl,w,h);
        auto bench=render.capture(w,h);
        CHECK(bench!=first && bench!=blocked);
        if (argc>=6) save(argv[5],bench);
        if (argc>=7) save(argv[6],open);
        // Check the mask stays round in a portrait viewport.
        render.draw(scout,480,720,false);
        auto portrait=render.capture(480,720);
        CHECK(portrait[4*(240+480*80)]<10 && portrait[4*(240+480*360)]>10);
        scout.pitch=1.4f;
        render.draw(scout,w,h,false);
        auto sky=render.capture(w,h);
        CHECK(sky!=view && sky[0]<10);
        render.draw(Player{},w,h);
        CHECK(first==render.capture(w,h));
        Simulation range(scene.world,geometry,Capture::diagnostic);
        Input equip;
        equip.selectRifle=true;
        CHECK(range.pump(std::chrono::milliseconds(10),equip));
        auto drawRifle=[&] {
            render.draw(range.player(),w,h,true,weaponView(range.weapon(),range.inventory()));
            return render.capture(w,h);
        };
        auto hip=drawRifle();
        CHECK(hip!=first);
        if (argc>=8) save(argv[7],hip);
        auto personal=[&](Player body,Rifle gun,int index) {
            render.draw(body,w,h,true,weaponView(gun,range.inventory()));
            auto frame=render.capture(w,h);
            if(index && argc>index) save(argv[index],frame);
            return frame;
        };
        Player down;
        down.pitch=-1.49f;
        auto boots=personal(down,{},18);
        CHECK(boots!=first);
        for(int i=0;i<16;++i) CHECK(scene.world.tick(down,{crouch}));
        CHECK(personal(down,{},19)!=boots);
        for(int i=0;i<16;++i) CHECK(scene.world.tick(down,{prone}));
        personal(down,{},22);
        down=Player{};
        down.pitch=-1.49f;
        for(int i=0;i<34;++i) CHECK(scene.world.tick(down,{forward}));
        CHECK(personal(down,{},23)!=boots);
        down.armed=true;
        personal(down,{},24);
        auto reloading=range.weapon();
        reloading.loading=131;
        auto release=personal(range.player(),reloading,20);
        reloading.loading=97;
        personal(range.player(),reloading,25);
        reloading.loading=75;
        auto removed=personal(range.player(),reloading,21);
        CHECK(removed!=release && release!=hip);
        // Exclude the top 48 pixels where the ammo counter turns amber.
        for(const auto* frame:{&release,&removed})
            CHECK(std::equal(frame->begin()+2*w*h,frame->end()-48*4*w,first.begin()+2*w*h));
        CHECK(personal(range.player(),{},0)==hip);
        equip.observing=true;
        for(int i=0;i<4;++i) CHECK(range.pump(std::chrono::milliseconds(50),equip));
        auto ads=drawRifle();
        CHECK(ads!=hip && ads[centre]>240 && ads[centre+1]<60);
        if (argc>=9) save(argv[8],ads);
        equip.fire=true;
        CHECK(range.pump(std::chrono::milliseconds(30),equip));
        CHECK(range.weapon().ammo(range.inventory())==19 && drawRifle()!=ads);
        for(int i=0;i<3;++i) CHECK(range.pump(std::chrono::milliseconds(50),equip));
        CHECK(range.contacts().entries.size()==1 && range.verify());
        // Keep all other state fixed while checking transient feedback.
        Player hipPlayer;
        hipPlayer.armed=true;
        Rifle flash;
        flash.cooldown=Rifle{}.interval;
        render.draw(hipPlayer,w,h,true,weaponView(flash,Inventory{}));
        auto burst=render.capture(w,h);
        if (argc>=12) save(argv[11],burst);
        CHECK(burst!=hip);
        flash.cooldown-=4;
        render.draw(hipPlayer,w,h,true,weaponView(flash,Inventory{}));
        CHECK(render.capture(w,h)==hip);
        Contacts strikes;
        strikes.add({3.1f,1.56f,-10.4675f},Surface::steel);
        strikes.tick=10;
        auto impacts=[&] {
            render.draw(p,w,h,true,{}, {},false,{},true,strikes.view());
            return render.capture(w,h);
        };
        auto sparks=impacts();
        if(argc>=13) save(argv[12],sparks);
        strikes.reset();
        strikes.add({3.1f,1.56f,-10.4675f},Surface::ordinary);
        strikes.tick=10;
        auto dust=impacts();
        CHECK(dust!=sparks && sparks!=first && dust!=first);
        CHECK(impacts()==dust);
        strikes.add({-3.1f,1.56f,-10.4675f},Surface::ordinary);
        auto both=impacts();
        int changed=0;
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
            int k=4*(y*w+x);
            if(x<w/2) changed+=both[k]!=dust[k];
            else CHECK(both[k]==dust[k]);
        }
        CHECK(changed>0);
        strikes.tick=131;
        CHECK(impacts()==first);
        strikes.add({3,1,0},Surface::demonstration);
        strikes.add({-3,1,0},Surface::demonstration);
        auto twin=impacts();
        CHECK(twin!=first && render.omittedLightFrames()==0);
        CHECK(impacts()==twin);
        for(int i=0;i<3;++i) strikes.add({float(i),1,0},Surface::demonstration);
        CHECK(impacts()!=first && render.omittedLightFrames()==1);
        strikes.reset();
        CHECK(impacts()==first && render.omittedLightFrames()==1);
        Player close;
        close.feet={-4.65f,0,10.65f};
        close.pitch=0;
        close.armed=true;
        Inventory wallKit;
        Rifle atWall;
        Input hold;
        hold.observing=true;
        for(int i=0;i<30;++i) atWall.tick(close,hold,wallKit,Queries{scene.world,geometry});
        CHECK(atWall.blocked && close.lowered==1);
        render.draw(close,w,h,true,weaponView(atWall,wallKit));
        auto lowered=render.capture(w,h);
        if (argc>=10) save(argv[9],lowered);
        CHECK(lowered[centre]<240 || lowered[centre+1]>60);
        hold.keys=leanRight;
        for(int i=0;i<40;++i) {
            CHECK(scene.world.tick(close,hold));
            atWall.tick(close,hold,wallKit,Queries{scene.world,geometry});
        }
        render.draw(close,w,h,true,weaponView(atWall,wallKit));
        auto raised=render.capture(w,h);
        if (argc>=11) save(argv[10],raised);
        CHECK(!atWall.blocked && raised[centre]>240 && raised[centre+1]<60);
        // Exercise the normal input, flight and replay path for this sheet.
        Simulation trial(scene.world,geometry,Capture::diagnostic);
        auto advance=[&](Input in,int ticks) {
            for(int i=0;i<ticks;++i) CHECK(trial.pump(std::chrono::milliseconds(10),in));
        };
        Input select;
        select.selectRifle=true;
        advance(select,1);
        int oldX=0,oldY=0;
        for(auto point:std::array<std::array<int,2>,10>{{
                {-49,-15},{-46,-14},{-50,-12},{49,-15},{51,-15},
                {47,-13},{-32,-15},{32,-14},{35,-16},{0,0}}}) {
            Input turn{0,point[0]-oldX,point[1]-oldY};
            oldX=point[0];
            oldY=point[1];
            advance(turn,1);
            Input focus;
            focus.observing=true;
            advance(focus,20);
            focus.fire=true;
            advance(focus,85);
            advance({},20);
        }
        const auto& group=trial.score();
        std::cout<<"Card shots="<<trial.weapon().shots<<" hits="<<group.count
                 <<" points="<<group.total<<std::endl;
        CHECK(trial.weapon().shots==10 && group.count==9 && group.total==63);
        for(int count:group.counts) CHECK(count>0);
        render.draw(trial.player(),w,h,true,weaponView(trial.weapon(),trial.inventory()),group,true);
        auto card=render.capture(w,h);
        if (argc>=14) save(argv[13],card);
        render.draw(trial.player(),w,h,true,weaponView(trial.weapon(),trial.inventory()),group,false);
        auto normal=render.capture(w,h);
        CHECK(card!=normal);
        render.draw(trial.player(),w,h,true,weaponView(trial.weapon(),trial.inventory()),group,true);
        CHECK(card==render.capture(w,h));
        Player inspect;
        inspect.feet={-3.1f,0,-9};
        inspect.pitch=-.08f;
        render.draw(inspect,w,h,true,{},group);
        auto marked=render.capture(w,h);
        render.draw(inspect,w,h);
        CHECK(marked!=render.capture(w,h));
        CHECK(trial.verify());
        // Rendered input must produce exactly the same state on headless replay.
        Simulation live(scene.world,geometry,Capture::diagnostic);
        for(int i=0;i<30;++i) {
            Input keys{forward | sprint, i%3-1, 0};
            CHECK(live.pump(std::chrono::milliseconds(50),keys));
            if (i%10==9) {
                auto before=live.player();
                render.draw(live.player(),w,h);
                CHECK(before==live.player() && first!=render.capture(w,h));
            }
        }
        CHECK(live.player().feet.z<10 && live.verify());
        p.yaw=1.1f;
        render.draw(p,w,h);
        CHECK(first!=render.capture(w,h));
        render.draw(Player{},w,h);
        CHECK(first==render.capture(w,h));
        Scene lane(Scene::Layout::grid);
        LocalClient local(backend,lane.world,lane.collision,lane.mesh,Capture::diagnostic);
        auto& bay=local.presentation;
        auto& test=local.simulation;
        {
            // Compare the projected paint centre against the independent ray-plane intersection.
            Inventory stock(true);
            Player p;
            for(int i=-8;i<=8;i++) {
                p.yaw=.47f+.068f*i;p.pitch=-.36f+.017f*i;
                bay.draw(p,w,h,true,{}, {},false,{},false,{},&stock,nullptr,lane.world.initial);
                auto px=bay.capture(w,h);
                Vec d=Vec{2.3f,0,13.5f}-p.camera();
                float z=infantry::dot(d,p.gaze());
                float cy=h*.5f*(1+infantry::dot(d,p.gazeUp())/(.62f*z));
                int y=int(cy);
                Vec ray=p.gaze()+p.gazeUp()*((2*(y+.5f)/h-1)*.62f);
                float cx=w*.5f+h*.5f*(2.3f*(-ray.y/p.camera().y)-ray.x)/(.62f*p.earAxis().x);
                int lo=w,hi=-1;
                for(int x=int(cx)-45;x<=int(cx)+45;++x){
                    int k=4*(y*w+x);
                    if(x>=0 && x<w && px[k]-px[k+2]>45){lo=std::min(lo,x);hi=std::max(hi,x);}
                }
                CHECK(hi>=lo && std::abs(.5f*(lo+hi+1)-cx)<.85f);
            }
            // The earlier yellow-only test missed motion in the grey survey lines.
            p.feet={40,0,58};
            for(int i=-8;i<=8;++i) {
                p.yaw=.47f+.055f*i;
                p.pitch=-.19f+.012f*i;
                bay.draw(p,w,h,true,{}, {},false,{},false);
                auto px=bay.capture(w,h);
                Vec d=Vec{45,0,48.5f}-p.camera();
                int y=int(h*.5f*(1+infantry::dot(d,p.gazeUp())/(.62f*infantry::dot(d,p.gaze()))));
                Vec ray=p.gaze()+p.gazeUp()*((2*(y+.5f)/h-1)*.62f);
                float cx=w*.5f+h*.5f*(5.f*(-ray.y/p.camera().y)-ray.x)/(.62f*p.earAxis().x);
                CHECK(cx>18 && cx<w-18 && y>=0 && y<h);
                auto red=[&](int x){return int(px[4*(y*w+x)]);};
                int mid=int(cx),base=(red(mid-14)+red(mid+14))/2;
                int lo=w,hi=-1;
                for(int x=mid-11;x<=mid+11;++x) if(red(x)>base+8) {
                    lo=std::min(lo,x); hi=std::max(hi,x);
                }
                CHECK(hi>=lo && std::abs(.5f*(lo+hi+1)-cx)<.9f);
            }
            Soil dirt;
            dirt.area=lane.world.soilArea;
            p.feet={0,0,54}; p.pitch=-1.1f; p.yaw=0;
            auto patch=[&] {
                bay.draw(p,w,h,true,{}, {},false,{},false,{},nullptr,nullptr,{},nullptr,&dirt);
                return bay.capture(w,h);
            };
            auto dry=patch();
            dirt.submit({{0,0,53.2f},{0,0,1},.4f,.28f,7500,3,.18f});
            dirt.commit();
            auto rut=patch();
            CHECK(rut!=dry && patch()==rut);
            p.feet={-14,0,12};
            for(int i=-5;i<=5;++i) {
                p.yaw=-1.57f+.08f*i;
                p.pitch=-.21f;
                bay.draw(p,w,h,true,{}, {},false,{},false,{},&stock,nullptr,lane.world.initial);
                auto px=bay.capture(w,h);
                for(int y=h/4;y<h*3/4;y++) for(int x=w/4;x<w*3/4;x++) {
                    int k=4*(y*w+x);
                    CHECK(px[k]-px[k+2]<=45);
                }
            }
        }
        struct SilentOutput {
            Mixer mixer;
            int updates{};
            bool available() const { return false; }
            void update(const Player&) { ++updates; }
        } silent;
        auto show=[&](int index) {
            bay.draw({},w,h,true,{}, {},false,test.actors().view(),true,test.contacts());
            auto frame=bay.capture(w,h);
            if(argc>index) save(argv[index],frame);
            return frame;
        };
        Input idle{};
        local.frame(std::chrono::milliseconds(10),idle,silent,false,w,h,true,false);
        CHECK(test.ticks()==1 && silent.updates==1);
        auto firstTick=bay.capture(w,h);
        bay.draw(test.player(),w,h,true,weaponView(test.weapon(),test.inventory()),test.score(),false,test.actors().view(),true,test.contacts(),
                 &test.inventory(),&test.flight(),test.objects(),test.vehicle(),&test.soil());
        CHECK(firstTick==bay.capture(w,h));
        idle.keys=reset;
        local.frame(std::chrono::milliseconds(10),idle,silent,true,w,h,true,false);
        CHECK(test.ticks()==2 && silent.updates==2);
        auto empty=show(26);
        Input aim{0,155,-14};
        aim.selectRifle=aim.observing=true;
        for(int i=0;i<20;++i) CHECK(test.pump(std::chrono::milliseconds(10),aim));
        aim.fire=true;
        for(int i=0;i<9 && test.contacts().entries.empty();++i) CHECK(test.pump(std::chrono::milliseconds(10),aim));
        CHECK(test.contacts().entries.size()==1 && test.contacts().entries[0].surface==Surface::demonstration);
        auto detonation=show(27);
        CHECK(empty!=detonation);
        // Hold the world still across projection changes, including a resize.
        Player optic;
        optic.yaw=.342f;
        optic.pitch=-.005f;
        optic.observing=true;
        auto throughLens=[&](bool pip,int width) {
            bay.draw(optic,width,h,pip,{}, {},false,{},false,test.contacts());
            return bay.capture(width,h);
        };
        const auto magnified=throughLens(true,w);
        CHECK(magnified!=throughLens(false,w));
        CHECK(!throughLens(true,w/2).empty());
        CHECK(throughLens(true,w)==magnified);
        bay.draw(optic,w,h,true,{}, {},false,{},false);
        CHECK(magnified!=bay.capture(w,h));
        for(int i=1;i<=610;++i) {
            CHECK(test.pump(std::chrono::milliseconds(10),aim));
            if(i==22) CHECK(show(28)!=detonation);
            if(i==96) CHECK(show(29)!=detonation);
            if(i==350) {
                show(30);
                // Only the rising smoke remains. Check both projections
                // and a second viewpoint without advancing simulation.
                optic.yaw=.46f;
                optic.pitch=.16f;
                const auto plume=throughLens(true,w);
                bay.draw(optic,w,h,true,{}, {},false,{},false);
                const auto bare=bay.capture(w,h);
                bool inLens=false;
                for(int y=h/2-90;y<h/2+90;++y) for(int x=w/2-90;x<w/2+90;++x) {
                    int red=4*(y*w+x);
                    if(plume[red]!=bare[red]) inLens=true;
                }
                CHECK(inLens);
                CHECK(throughLens(true,w)==plume);
                Player side;
                side.feet={22,0,-6};
                side.yaw=-1.57f;
                side.pitch=.24f;
                bay.draw(side,w,h,false,{}, {},false,{},false,test.contacts());
                const auto profile=bay.capture(w,h);
                bay.draw(side,w,h,false,{}, {},false,{},false);
                CHECK(profile!=bay.capture(w,h));
            }
        }
        auto clear=show(31);
        bay.draw({},w,h,true,{}, {},false,test.actors().view());
        CHECK(clear==bay.capture(w,h));
        {
            Player crossing;
            crossing.feet={-6,0,4.86f};
            crossing.pitch=-.48f;
            crossing.packed=crossing.armed=true;
            auto drawCrossing=[&] {
                bay.draw(crossing,w,h,true,weaponView(test.weapon(),test.inventory()));
                return bay.capture(w,h);
            };
            auto before=drawCrossing();
            Input hold;
            hold.traverse=true;
            CHECK(lane.world.tick(crossing,hold));
            CHECK(crossing.crossing.kind==Crossing::window);
            for(int i=0;i<24;++i) CHECK(lane.world.tick(crossing,{}));
            auto during=drawCrossing();
            CHECK(before!=during && drawCrossing()==during);
            auto bore=crossing.look();
            CHECK(lane.world.tick(crossing,{0,460,0}));
            CHECK(crossing.look()==bore && drawCrossing()!=during);
            if(argc>56) save(argv[56],during);
        }
        // Exercise the same inventory, pointer and replay path as Windows.
        idle.keys=reset;
        local.frame(std::chrono::milliseconds(10),idle,silent,false,w,h,true,false);
        InventoryMenu menu;
        menu.open=true;
        Input look{0,-436,289};
        look.toggleFreeze=true;
        auto inventoryFrame=[&](int width=1280) {
            local.frame(std::chrono::milliseconds(10),look,silent,false,width,h,true,false,&menu);
            return bay.capture(width,h);
        };
        auto kitFrame=inventoryFrame();
        CHECK(menu.state.nearCrate && menu.state.total(0)==8 && menu.state.item(0,2)==13);
        if(argc>32) save(argv[32],kitFrame);
        // Last visible row and scroll boundaries in a pillarboxed window.
        menu.pointer(600,793,2000,900);
        CHECK(menu.state.hover==menu.state.item(0,6));
        menu.scroll(-1);
        menu.pointer(600,761,2000,900);
        CHECK(menu.state.hover==menu.state.item(0,7));
        menu.scroll(1);
        menu.pointer(600,794,2000,900);
        CHECK(menu.state.hover<0 && menu.state.column==Store::crate);
        menu.pointer(600,820,2000,900);
        CHECK(menu.state.column==Store::none);
        auto anchorFor=[&](Action action) {
            return interactionAnchor(test.interactionFocus(false),test.player(),test.inventory(),
                {lane.world,lane.collision,test.actors().view()},action);
        };
        menu.open=false;
        auto cratePrompt=inventoryFrame();
        auto lid=anchorFor(Action::equipment);
        CHECK(menu.canInteract && lid.source==InteractionAnchor::crate && lid.point==lane.world.supplyAnchor);
        CHECK(menu.selector.relative(1)==Action::none);
        if(argc>49) save(argv[49],cratePrompt);
        look.mx=18;
        auto shifted=inventoryFrame();
        CHECK(anchorFor(Action::equipment).point==lid.point && shifted!=cratePrompt);
        look.mx=-18;
        inventoryFrame();
        menu.open=true;
        inventoryFrame();
        auto gearPoint=[&](int x,int y) {
            menu.pointer(int(std::lround((x+320)*w/1600.)),int(std::lround(y*h/900.)),w,h);
        };
        auto exchange=[&](int x,int y,int destX,int destY) {
            gearPoint(x,y);
            menu.down();
            gearPoint(destX,destY);
            menu.up(look.transfer);
            return inventoryFrame();
        };
        auto swapped=exchange(80,629,715,289);
        CHECK(swapped!=kitFrame && test.inventory().stowed(contentsOf(23)));
        CHECK(!test.inventory().carried() && menu.state.total(2)==0);
        if(argc>38) save(argv[38],swapped);
        CHECK(menu.state.item(0,3)==20);
        auto storedVest=exchange(275,563,275,563);
        CHECK(menu.state.opened==contentsOf(20) && !menu.state.ground && menu.state.total(0)==3);
        if(argc>41) save(argv[41],storedVest);
        exchange(75,431,710,365);
        CHECK(test.inventory().carried()==20 && test.inventory().where(2)==contentsOf(23));
        exchange(710,365,80,563);
        CHECK(test.inventory().carried()==0 && test.inventory().ammunition==Inventory(true).ammunition);
        exchange(50,289,50,289);
        CHECK(menu.state.storage(0)==Store::crate && menu.state.item(0,3)==20);
        exchange(80,563,715,289);
        CHECK(test.inventory()==Inventory(true) && menu.state.total(2)==3);
        exchange(80,695,1060,289);
        CHECK(test.inventory().stowed(contentsOf(24)));
        exchange(80,563,1060,289);
        CHECK(test.inventory()==Inventory(true));
        exchange(80,563,400,289);
        CHECK(test.inventory().stowed(contentsOf(22)));
        exchange(80,563,400,289);
        CHECK(test.inventory()==Inventory(true));
        gearPoint(699,365);
        menu.down();
        gearPoint(1025,497);
        menu.up(look.transfer);
        CHECK(look.transfer.id==1 && look.transfer.to==contentsOf(21));
        auto moved=inventoryFrame();
        CHECK(moved!=kitFrame && test.inventory().where(1)==contentsOf(21));
        CHECK(!inventoryFrame(w/2).empty());
        CHECK(inventoryFrame()!=kitFrame);
        if(argc>33) save(argv[33],moved);
        menu.open=false;
        local.frame(std::chrono::milliseconds(10),look,silent,false,w,h,true,true,&menu);
        CHECK(bay.capture(w,h)!=moved);
        menu.open=true;
        CHECK(inventoryFrame()==moved);
        // Move the brake from the pack to the physical muzzle slot.
        // Row zero now holds the magazine just transferred from the vest.
        gearPoint(1030,497);
        menu.down();
        gearPoint(410,190);
        menu.up(look.transfer);
        CHECK(look.transfer.id==15 && look.transfer.to==Store::muzzle);
        inventoryFrame();
        CHECK(test.inventory().work.active());
        for(int i=0;i<21;++i) CHECK(test.pump(std::chrono::milliseconds(80),look));
        CHECK(test.pump(std::chrono::milliseconds(20),look));
        auto attached=inventoryFrame();
        CHECK(test.inventory().fittings().brake && attached!=moved);
        if(argc>34) save(argv[34],attached);
        Player aimed;
        aimed.armed=true;
        aimed.aim=1;
        auto scoped=[&](const Inventory& kit) {
            bay.draw(aimed,w,h,true,weaponView(test.weapon(),kit));
            return bay.capture(w,h);
        };
        auto withSight=scoped(test.inventory());
        aimed.physical.arm[0]=0;
        aimed.physical.phase=infantry::pi*.5f;
        auto oneHand=scoped(test.inventory());
        int displaced=h/2-int(std::lround(std::tan(aimed.physical.sway(false))*h*.5f*1.55f/.62f));
        int dotPixel=4*(displaced*w+w/2);
        CHECK(oneHand[dotPixel]>240 && oneHand[dotPixel+1]<60 && oneHand!=withSight);
        if(argc>55) save(argv[55],oneHand);
        aimed.physical={};
        gearPoint(830,190);
        menu.down();
        gearPoint(1030,629);
        menu.up(look.transfer);
        CHECK(look.transfer.id==14 && look.transfer.to==contentsOf(21));
        CHECK(test.pump(std::chrono::milliseconds(10),look));
        for(int i=0;i<21;++i) CHECK(test.pump(std::chrono::milliseconds(80),look));
        CHECK(test.pump(std::chrono::milliseconds(20),look));
        auto bare=scoped(test.inventory());
        int middle=4*((h/2)*w+w/2);
        auto redDot=[&](const auto& frame) {return frame[middle]>240 && frame[middle+1]<60;};
        CHECK(redDot(withSight) && !redDot(bare) && bare!=withSight);
        if(argc>35) save(argv[35],bare);
        idle.keys=reset;
        local.frame(std::chrono::milliseconds(10),idle,silent,false,w,h,true,false);
        CHECK(test.inventory()==Inventory(true));
        look={0,0,465};
        look.toggleFreeze=true;
        menu={};
        menu.open=true;
        inventoryFrame();
        CHECK(menu.state.ground);
        auto drag=[&](int x,int y,int a,int b) {
            gearPoint(x,y);
            menu.down();
            gearPoint(a,b);
            menu.up(look.transfer);
        };
        drag(1050,289,100,365);
        inventoryFrame();
        CHECK(menu.state.item(0,0)==21 && menu.state.total(3)==0);
        if(argc>39) save(argv[39],bay.capture(w,h));
        drag(275,365,275,365);
        auto opened=inventoryFrame();
        CHECK(menu.state.opened==contentsOf(21) && menu.state.total(0)==3 && menu.state.total(3)==0);
        if(argc>40) save(argv[40],opened);
        drag(80,365,710,629);
        inventoryFrame();
        CHECK(test.inventory().where(9)==contentsOf(20) && test.inventory().first(Store::ruck)==-1);
        drag(710,563,100,563);
        inventoryFrame();
        CHECK(test.inventory().where(9)==contentsOf(21) && menu.state.total(0)==3);
        drag(53,289,53,289);
        inventoryFrame();
        CHECK(menu.state.item(0,0)==21);
        drag(100,365,1050,289);
        inventoryFrame();
        CHECK(test.inventory()==Inventory(true) && menu.state.total(3)==3);
        drag(649,100,100,365);
        auto ground=inventoryFrame();
        CHECK(menu.state.item(0,0)==17 && !test.inventory().hasRifle());
        if(argc>36) save(argv[36],ground);
        menu.open=false;
        auto groundPrompt=inventoryFrame();
        auto loose=anchorFor(Action::equipment);
        CHECK(menu.canInteract && loose.source==InteractionAnchor::ground);
        CHECK(loose.point==(test.inventory().placement(17)+Vec{0,.045f,0}));
        if(argc>50) save(argv[50],groundPrompt);
        menu.open=true;
        inventoryFrame();
        const Player floorCamera=test.player();
        auto looseFrame=[&](const Inventory& kit) {
            bay.draw(floorCamera,w,h,true,{}, {},false,test.actors().view(),false,{},&kit);
            return bay.capture(w,h);
        };
        auto dropped=looseFrame(test.inventory());
        auto clearFloor=looseFrame(Inventory(true));
        CHECK(clearFloor!=dropped && looseFrame(test.inventory())==dropped);
        if(argc>37) save(argv[37],dropped);
        drag(100,365,649,100);
        inventoryFrame();
        CHECK(test.inventory()==Inventory(true) && test.player().armed);
        CHECK(looseFrame(test.inventory())==clearFloor);
        Projectiles trail;
        auto tracerFrame=[&] {
            bay.draw(floorCamera,w,h,true,{}, {},false,test.actors().view(),false,{},nullptr,&trail);
            return bay.capture(w,h);
        };
        auto dir=test.player().look();
        trail.launch(test.player().camera()+dir*1.55f,dir*420,Ammo::ball);
        CHECK(tracerFrame()==clearFloor);
        trail.rounds[0].ammo=Ammo::tracer;
        CHECK(tracerFrame()!=clearFloor);
        trail.rounds[0].ticks=0;
        CHECK(tracerFrame()==clearFloor);
        for(int i=0;i<int(Item::count);++i) CHECK(!gearModel(Item(i),test.inventory()).empty());
        menu={};
        look={reset};
        inventoryFrame();
        look={right};
        look.toggleFreeze=true;
        for(int i=0;i<4;++i) CHECK(test.pump(std::chrono::milliseconds(80),look));
        look={};
        for(int i=0;i<3;++i) CHECK(test.pump(std::chrono::milliseconds(80),look));
        look={0,420,405};
        auto prompt=inventoryFrame();
        auto source=test.nearby().soldier;
        CHECK(source==test.actors().get(infantry::casualtyId).host);
        auto withoutPrompt=[&] {
            bay.draw(test.player(),w,h,true,weaponView(test.weapon(),test.inventory()),test.score(),
                     false,test.actors().view(),true,test.contacts(),&test.inventory(),&test.flight());
            return bay.capture(w,h);
        };
        auto clothed=withoutPrompt();
        CHECK(menu.canInteract && prompt!=clothed);
        CHECK(anchorFor(Action::equipment).source==InteractionAnchor::soldier);
        if(argc>42) save(argv[42],prompt);
        menu.open=true;
        auto soldier=inventoryFrame();
        if(argc>43) save(argv[43],soldier);
        CHECK(!menu.canInteract && menu.state.total(0)==7);
        auto rifle=menu.state.item(0,0);
        int vest=menu.state.item(0,2);
        exchange(275,497,275,497);
        CHECK(menu.state.opened==contentsOf(vest) && menu.state.total(0)==1);
        exchange(80,365,1010,629);
        CHECK(test.inventory().carried()==80 && menu.state.total(0)==0);
        exchange(55,289,55,289);
        CHECK(!menu.canInteract && menu.state.total(0)==7);
        exchange(80,629,1040,629);
        CHECK(test.actors().get(infantry::casualtyId).kit.head<0 && withoutPrompt()!=clothed);
        exchange(80,365,620,110);
        CHECK(test.inventory().primary()==rifle && test.inventory().first({Store::primary,source})==17);
        look={reset};
        inventoryFrame();
        menu={};
        look={0,-436,289};
        inventoryFrame();
        CHECK(menu.canInteract);
        menu.open=true;
        inventoryFrame();
        exchange(85,289,85,289);
        CHECK(menu.state.total(0)==2);
        auto box=menu.state.item(0,1);
        CHECK(test.inventory().kind(box)==Item::ammoBox);
        exchange(715,365,87,431);
        CHECK(test.inventory().work.active());
        for(int i=0;i<3;++i) CHECK(test.pump(std::chrono::milliseconds(80),look));
        auto handling=inventoryFrame();
        CHECK(test.inventory().rounds(box)==21 && test.inventory().rounds(1)==19);
        if(argc>44) save(argv[44],handling);
        look.cancelWork=true;
        inventoryFrame();
        exchange(87,431,715,365);
        for(int i=0;i<3;++i) CHECK(test.pump(std::chrono::milliseconds(80),look));
        inventoryFrame();
        CHECK(test.inventory()==Inventory(true));
        // Fire from spawn, approach the frozen guard and use the real selector.
        menu={};
        auto advanceCareTest=[&](Input input,int ticks) {
            for(int i=0;i<ticks;++i) CHECK(test.pump(std::chrono::milliseconds(10),input));
        };
        advanceCareTest({reset},1);
        Input shot{0,245,34};
        shot.toggleFreeze=shot.selectRifle=shot.observing=true;
        advanceCareTest(shot,24);
        shot={};
        shot.fire=shot.observing=true;
        advanceCareTest(shot,4);
        advanceCareTest({},24);
        auto faceArm=[&] {
            auto arm=test.actors().view().bodies[1].joints.forearm[1];
            auto& player=test.player();
            Vec d=arm.point({0,-.16f,0})-player.camera();
            return Input{0,int(std::lround((std::atan2(d.x,-d.z)-player.yaw)/.0022f)),
                         int(std::lround((player.pitch-std::asin(d.y/infantry::length(d)))/.0022f))};
        };
        auto approach=faceArm();
        approach.keys=forward;
        advanceCareTest(approach,107);
        advanceCareTest({},25);
        look=faceArm();
        auto firstChoice=inventoryFrame();
        CHECK(menu.canInteract && menu.selector.options.target.site==Site::leftArm);
        CHECK(menu.selector.action()==Action::dress);
        menu.selector.wheel(-120);
        auto sliding=inventoryFrame();
        CHECK(menu.selector.slide>0 && menu.selector.relative(-1)==Action::dress);
        for(int i=0;i<12;++i) inventoryFrame();
        auto treatmentPrompt=inventoryFrame();
        CHECK(menu.selector.slide==0 && sliding!=treatmentPrompt);
        CHECK(menu.selector.action()==Action::pressure && treatmentPrompt!=firstChoice);
        auto armAnchor=anchorFor(Action::pressure);
        CHECK(armAnchor.source==InteractionAnchor::soldier);
        CHECK(infantry::length(armAnchor.point-test.actors().view().bodies[1].joints.forearm[1].point({0,-.17f,0}))<.01f);
        if(argc>47) save(argv[47],treatmentPrompt);
        look.use=menu.selector.request();
        inventoryFrame();
        CHECK(test.care().active() && menu.selector.busy && look.use.action==Action::none);
        menu.selector.wheel(-120);
        CHECK(menu.selector.action()==Action::pressure);
        advanceCareTest({},test.care().remaining/2);
        auto halfway=inventoryFrame();
        CHECK(halfway!=treatmentPrompt);
        if(argc>48) save(argv[48],halfway);
        advanceCareTest({},test.care().remaining);
        inventoryFrame();
        CHECK(!test.care().active() && !menu.selector.busy);
        CHECK(test.actors().view().bodies[1].applied[int(Site::leftArm)]&infantry::Patient::mark(Action::pressure));
        // Grid self-care uses real window coordinates, including the scale
        // and margins shared with the inventory shader.
        menu={};
        menu.open=true;
        look={reset};
        auto healthy=inventoryFrame();
        look.testInjury=true;
        auto injured=inventoryFrame();
        CHECK(healthy!=injured && test.health().wounds.size()==1);
        auto& preview=menu.self;
        auto arm=inspectionPose().forearm[1].point({0,-.17f,0});
        int sx=int(std::lround((800+preview.centre+arm.x*preview.scale)*w/1600.f));
        int sy=int(std::lround((450+(.9f-arm.y)*preview.scale)*h/900.f));
        menu.pointer(sx/2,h/4+sy/2,w/2,h);
        CHECK(preview.hover==Site::leftArm);
        menu.pointer(sx,sy,w,h);
        auto selfPrompt=inventoryFrame();
        CHECK(preview.hover==Site::leftArm && selfPrompt!=injured && preview.choice.action()==Action::dress);
        if(argc>51) save(argv[51],selfPrompt);
        menu.scroll(-120);
        for(int i=0;i<13;++i) inventoryFrame();
        CHECK(preview.choice.action()==Action::pressure);
        menu.press();
        menu.release(look);
        CHECK(look.use.action==Action::pressure);
        inventoryFrame();
        CHECK(test.care().active() && preview.busy);
        int supply=test.care().supply;
        menu.pointer(850,430,w,h);
        advanceCareTest({},test.care().remaining/2);
        auto treating=inventoryFrame();
        CHECK(treating!=selfPrompt && test.inventory().where(supply)!=Store::none);
        if(argc>52) save(argv[52],treating);
        look.cancelWork=true;
        inventoryFrame();
        CHECK(!preview.busy && test.inventory().where(supply)!=Store::none);
        menu.pointer(sx,sy,w,h);
        menu.scroll(-120);
        menu.press();
        menu.release(look);
        inventoryFrame();
        CHECK(test.care().active() && test.care().supply==supply);
        advanceCareTest({},test.care().remaining);
        menu.pointer(850,430,w,h);
        auto treated=inventoryFrame();
        CHECK(treated!=injured && !preview.busy && test.inventory().where(supply)==Store::none);
        if(argc>53) save(argv[53],treated);
        menu.pointer(sx,sy,w,h);
        menu.press();
        menu.pointer(sx+185,sy,w,h);
        menu.release(look);
        auto rotated=inventoryFrame();
        CHECK(rotated!=treated && !test.care().active());
        if(argc>54) save(argv[54],rotated);
        look.testInjury=true;
        inventoryFrame();
        look.testInjury=true;
        auto blackout=inventoryFrame();
        CHECK(!test.health().vitals.awake() && blackout[0]<5 && blackout[middle]<5);
        look={reset};
        menu={};
        inventoryFrame();
        CHECK(test.health().wounds.empty());

        CHECK(FreeCamera::allowed(false,false,false) && FreeCamera::allowed(true,true,false));
        CHECK(!FreeCamera::allowed(true,false,false) && !FreeCamera::allowed(true,true,true));
        FreeCamera fly;
        fly.toggle();
        auto before=test.player();
        auto tick=test.ticks();
        Input keys{forward|jump|sprint,120,-60};
        keys.fire=keys.reload=keys.observing=true;
        local.frame(std::chrono::milliseconds(50),keys,silent,true,w,h,true,true,&menu,&fly);
        auto air=bay.capture(w,h);
        CHECK(test.ticks()==tick+5 && test.player().feet==before.feet);
        CHECK(test.player().yaw==before.yaw && !test.player().observing && !test.weapon().loading);
        CHECK(!keys.mx && !keys.my && !fly.view.armed && fly.view.camera().y>before.camera().y);
        CHECK(std::abs(infantry::length(fly.view.camera()-before.camera())-.75f)<.001f);
        fly.scroll(100);
        CHECK(fly.speed==500);
        keys={crouch|sprint};
        auto high=fly.view.camera().y;
        fly.advance(before,keys,.1f);
        CHECK(std::abs(fly.view.camera().y-high+50)<.001f);
        CHECK(FreeCamera::allowed(true,false,false,true) && !FreeCamera::allowed(true,true,true,true));
        fly.maximum=5000*FreeCamera::limitUnit;
        fly.scroll(100);
        high=fly.view.camera().y;
        fly.advance(before,keys,.1f);
        CHECK(fly.speed==100000 && std::abs(fly.view.camera().y-high+10000)<.01f);
        fly.scroll(-100);
        CHECK(fly.speed==1);
        fly.toggle();
        keys={};
        local.frame(std::chrono::milliseconds(10),keys,silent,true,w,h,true,false,&menu,&fly);
        CHECK(bay.capture(w,h)!=air && test.player().feet==before.feet && test.verify());
        std::cout<<"PASS detached flight, neutral simulation input and return"<<std::endl;
    }
    {
        Scene wall(Scene::Empty{});
        wall.box(0,-10,15,30,25,.5f,0x999999);
        Presentation covered(backend,wall.world,wall.collision,wall.mesh);
        Contacts blast;
        blast.add({0,1,-6},Surface::demonstration);
        blast.tick=350;
        covered.draw({},w,h,false,{}, {},false,{},false);
        auto opaque=covered.capture(w,h);
        covered.draw({},w,h,false,{}, {},false,{},false,blast.view());
        CHECK(opaque==covered.capture(w,h));
    }
#ifndef TOP_VULKAN
    eglMakeCurrent(d,nullptr,nullptr,nullptr);
    eglDestroyContext(d,context);
    eglDestroySurface(d,surface);
    eglTerminate(d);
#endif
    std::cout<<"PASS shader, depth pass, optics, camera turn and repeat frame\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
