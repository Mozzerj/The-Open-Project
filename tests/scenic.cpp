// Linux EGL review for creators. Render a real mission with the normal streaming
// and lighting paths. Block only in this offline tool, never during gameplay.
// scenic primary.json extra_dir mission output.ppm width x y z yaw pitch zoom
#include "../src/range/client.hpp"
#include "../src/range/content.hpp"
#include <fstream>
#include <iostream>
extern "C" {
void* eglGetDisplay(void*);
unsigned eglInitialize(void*,int*,int*);
unsigned eglBindAPI(unsigned);
unsigned eglChooseConfig(void*,const int*,void**,int,int*);
void* eglCreatePbufferSurface(void*,void*,const int*);
void* eglCreateContext(void*,void*,void*,const int*);
unsigned eglMakeCurrent(void*,void*,void*,void*);
void (*eglGetProcAddress(const char*))();
}
using namespace top::range;
int main(int argc,char** argv) try {
    using top::content::check;
    check(argc==12,"Expected primary extra mission output width x y z yaw pitch zoom");
    int w=std::stoi(argv[5]),h=w*9/16;
    check(w>=256 && w<=4096,"Expected width from 256 to 4096");
    constexpr int end=0x3038;
    void* d=eglGetDisplay(nullptr);
    check(d && eglInitialize(d,nullptr,nullptr) && eglBindAPI(0x30A2),"Use EGL_PLATFORM=surfaceless");
    int config[]{0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3025,24,end};
    int count=0;
    void* cfg=nullptr;
    check(eglChooseConfig(d,config,&cfg,1,&count) && count,"Missing GL config");
    int dims[]{0x3057,w,0x3056,h,end};
    auto surface=eglCreatePbufferSurface(d,cfg,dims);
    auto context=eglCreateContext(d,cfg,nullptr,nullptr);
    check(context && surface && eglMakeCurrent(d,surface,surface,context),"Missing GL context");
    data::Library index(argv[1],argv[2],true,{}, {},true);
    for(auto& issue:index.issues) std::cerr<<issue<<'\n';
    data::Library library(index.catalog,argv[3],true,false);
    auto& mission=library.missions.at(argv[3]);
    mission.install();
    Scene scene(mission.layout);
    mission.prepare(scene);
    Simulation sim(scene.world,scene.collision,Capture::diagnostic);
    Presentation demo(eglGetProcAddress,scene.world,scene.collision,scene.mesh);
    Player p;
    p.feet={std::stof(argv[6]),std::stof(argv[7]),std::stof(argv[8])};
    p.eye=0;
    p.yaw=std::stof(argv[9]);
    p.pitch=std::stof(argv[10]);
    p.focusZoom=std::stof(argv[11]);
    std::cout<<mission.id<<" spawn height "<<sim.player().feet.y<<" camera ground "<<sim.soil().ground(p.feet.x,p.feet.z)<<std::endl;
    BindingScope scope(scene.world.definitions());
    for(int i=0;i<4000;++i){
        demo.prepareScenery(p,w,h,false,&sim.soil());
        if(!demo.waitingForScenery()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    std::cout<<"ready"<<std::endl;
    auto draw=[&]{
        demo.draw(p,w,h,false,{}, {},false,{},false,{},nullptr,nullptr,{},
                  sim.vehicle(),&sim.soil(),Lighting{sim.solarHour()});
    };
    draw();
    if(std::getenv("SCENIC_TIMING")){
        auto finish=reinterpret_cast<void(*)()>(eglGetProcAddress("glFinish"));
        finish();
        for(int i=0;i<7;++i){
            auto start=std::chrono::steady_clock::now();
            draw();
            finish();
            std::cout<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" ";
        }
        std::cout<<"ms incl GL wait"<<std::endl;
    }
    auto pixels=demo.capture(w,h);
    auto stats=demo.stats(true);
    std::cout<<w<<"x"<<h<<" draws "<<stats.calls<<" trees "<<stats.trees<<" tris "<<stats.triangles
             <<" pending "<<stats.pendingTiles<<" deferred "<<stats.capacityDeferred
             <<" visible bytes "<<stats.visibleMeshBytes<<std::endl;
    std::ofstream out(argv[4],std::ios::binary);
    out<<"P6\n"<<w<<' '<<h<<"\n255\n";
    for(int y=h-1;y>=0;--y) for(int x=0;x<w;++x)
        out.write(reinterpret_cast<const char*>(&pixels[4*(x+y*w)]),3);
    check(out.good() && !stats.pendingTiles,"Capture failed or terrain did not settle");
} catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
