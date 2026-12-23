// Linux-only optional offscreen OpenGL test. No display server required.
#include "../src/range/renderer.hpp"
#include <fstream>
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
#define CHECK(e) do { if (!(e)) throw std::runtime_error(#e); } while(false)
using namespace top::range;
int main(int argc,char** argv) try {
    constexpr int w=1280,h=720,end=0x3038;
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
    {
        Scene scene;
        Renderer render(eglGetProcAddress,scene.mesh);
        Player p;
        render.draw(p,w,h);
        auto first=render.capture(w,h);
        if (argc==2) {
            std::ofstream image(argv[1],std::ios::binary);
            image<<"P6\n"<<w<<' '<<h<<"\n255\n";
            for(int y=h-1;y>=0;--y) for(int x=0;x<w;++x)
                image.write(reinterpret_cast<const char*>(&first[4*(x+y*w)]),3);
            CHECK(image.good());
        }
        // Rendered input must produce exactly the same state on headless replay.
        Simulation live(scene.world);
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
    }
    eglMakeCurrent(d,nullptr,nullptr,nullptr);
    eglDestroyContext(d,context);
    eglDestroySurface(d,surface);
    eglTerminate(d);
    std::cout<<"PASS OpenGL shader, depth pass, camera turn and repeat frame\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
