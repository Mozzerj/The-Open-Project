#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "../peak_memory.hpp"
#include "renderer.hpp"
#include "audio_windows.hpp"
#include <stdexcept>
#include <thread>

namespace {
using namespace top::range;
using Clock = std::chrono::steady_clock;
Input controls;
bool inspect=false;
bool review=false, pip=true, muted=false, toggleBeacon=false;
bool running=true, focused=false, captured=false, restart=true;

void require(bool ok,const char* operation) {
    if (!ok) throw std::runtime_error(std::string(operation)+" failed, Win32 "+std::to_string(GetLastError()));
}

void capture(HWND window,bool enabled) {
    controls={};
    inspect=review=false;
    restart=true;
    captured=false;
    ClipCursor(nullptr);
    if (enabled && focused && !IsIconic(window)) {
        RECT area{};
        GetClientRect(window,&area);
        if (area.right>0 && area.bottom>0) {
            MapWindowPoints(window,nullptr,reinterpret_cast<POINT*>(&area),2);
            captured=ClipCursor(&area)!=FALSE;
        }
    }
    SetCursor(captured ? nullptr : LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));
}

unsigned key_for(WPARAM key) {
    switch (key) {
        case 'Q': return leanLeft;
        case 'E': return leanRight;
        case 'Z': return prone;
        case 'W': return forward;
        case 'S': return back;
        case 'A': return left;
        case 'D': return right;
        case VK_SHIFT: return sprint;
        case VK_CONTROL: return crouch;
        default: return 0;
    }
}

LRESULT CALLBACK events(HWND window,UINT msg,WPARAM key,LPARAM data) {
    switch (msg) {
        case WM_SETFOCUS: focused=true; restart=true; return 0;
        case WM_KILLFOCUS: focused=false; capture(window,false); return 0;
        case WM_ENTERSIZEMOVE: capture(window,false); return 0;
        case WM_SIZE:
            if (key==SIZE_MINIMIZED) capture(window,false);
            else if (captured) capture(window,true);
            return 0;
        case WM_LBUTTONDOWN:
            if (!captured) capture(window,true);
            else if (!review) controls.fire=true;
            return 0;
        case WM_RBUTTONDOWN: controls.observing=captured; return 0;
        case WM_RBUTTONUP: controls.observing=false; return 0;
        case WM_SETCURSOR:
            if (captured && LOWORD(data)==HTCLIENT) { SetCursor(nullptr); return TRUE; }
            break;
        case WM_INPUT: {
            RAWINPUT raw{};
            UINT bytes=sizeof(raw);
            if (captured && GetRawInputData(reinterpret_cast<HRAWINPUT>(data),RID_INPUT,
                    &raw,&bytes,sizeof(RAWINPUTHEADER))==sizeof(raw) &&
                    raw.header.dwType==RIM_TYPEMOUSE && !(raw.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)) {
                controls.mx+=std::clamp(int(raw.data.mouse.lLastX),-2048,2048);
                controls.my+=std::clamp(int(raw.data.mouse.lLastY),-2048,2048);
            }
            break;
        }
        case WM_KEYDOWN:
            if (key==VK_ESCAPE) running=false;
            if ((data&(1L<<30))==0 && key==VK_TAB) capture(window,!captured);
            if (captured) {
                controls.keys|=key_for(key);
                if (!(data&(1L<<30))) {
                    if (key==VK_SPACE) controls.keys|=jump;
                    if (key=='1' || key=='2') {
                        controls.selectRifle=key=='1';
                        controls.selectOptics=key=='2';
                    }
                    if (key=='T') review=true;
                    if (key=='F') inspect=true;
                    if (key=='R') controls.reload=true;
                    if (key=='M') {
                        muted=!muted;
                        std::cout<<"Audio muted="<<muted<<std::endl;
                    }
                    if (key=='P') pip=!pip;
                    if (key==VK_F6) controls.toggleFreeze=!controls.toggleFreeze;
                    if (key==VK_F7) controls.toggleInfantry=!controls.toggleInfantry;
                    if (key==VK_F8) toggleBeacon=true;
                    if (key==VK_F9) controls.keys|=reset;
                }
            }
            return 0;
        case WM_KEYUP:
            if (key=='T') review=false;
            if (key=='F') inspect=false;
            controls.keys&=~key_for(key);
            return 0;
        case WM_CLOSE: running=false; return 0;
        case WM_ERASEBKGND: return TRUE;
        case WM_DESTROY: running=false; return 0;
    }
    return DefWindowProcW(window,msg,key,data);
}

PROC resolve(const char* symbol) {
    auto fn=wglGetProcAddress(symbol);
    auto address=reinterpret_cast<std::intptr_t>(fn);
    if (address>=-1 && address<=3)
        fn=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),symbol);
    return fn;
}

void play(HWND window,HDC dc) {
    Scene scene;
    Sight geometry(scene.mesh);
    Simulation simulation(scene.world,geometry);
    Renderer renderer(resolve,scene,geometry);
    scene.mesh.clear();
    scene.mesh.shrink_to_fit();
    Audio audio;
    Vec beacon{};
    bool beaconOn=false;
    auto nextPing=Clock::now();
    std::cout<<"Audio "<<(audio.available() ? "XAudio2 ready (stereo)" : "unavailable, continuing silently")<<std::endl;
    RAWINPUTDEVICE mouse{1,2,0,window};
    require(RegisterRawInputDevices(&mouse,1,sizeof(mouse))!=FALSE,"Raw mouse");
    ShowWindow(window,SW_SHOW);
    UpdateWindow(window);
    focused=GetFocus()==window;
    capture(window,focused);
    std::vector<double> intervals;
    auto last=Clock::now(),report=last;
    std::uint64_t frames=0;
    while (running) {
        MSG event{};
        while (PeekMessageW(&event,nullptr,0,0,PM_REMOVE)) {
            if (event.message==WM_QUIT) running=false;
            TranslateMessage(&event);
            DispatchMessageW(&event);
        }
        if (!running) break;
        RECT client{};
        GetClientRect(window,&client);
        audio.mute(muted || !captured || !focused);
        if (!captured || !focused || IsIconic(window) || !client.right || !client.bottom) {
            SetWindowTextW(window,L"The Open Project  /  RIDGE 01  /  Click to resume");
            WaitMessage();
            continue;
        }
        auto now=Clock::now();
        if (restart) {
            last=report=now;
            restart=false;
            SetWindowTextW(window,L"The Open Project  /  RIDGE 01  /  1 rifle  /  2 rangefinder  /  RMB aim  /  LMB fire  /  R reload  /  F inspect  /  F6 freeze  /  F7 soldiers  /  T scores  /  F8 sound test  /  M mute  /  Tab releases mouse");
        } else {
            intervals.push_back(std::chrono::duration<double,std::milli>(now-last).count());
        }
        const auto priorDepot=simulation.depot();
        const Rifle previous=simulation.weapon();
        if (!simulation.pump(std::chrono::duration_cast<std::chrono::nanoseconds>(now-last),controls))
            throw std::runtime_error("Simulation rejected an input");
        const auto& depot=simulation.depot();
        if(depot.pending && !priorDepot.pending)
            std::cout<<"Infantry return pending. Step away from their positions."<<std::endl;
        const auto& listener=simulation.player();
        if (toggleBeacon) {
            toggleBeacon=false;
            beaconOn=!beaconOn;
            Vec axis=listener.lateral();
            beacon=listener.camera()+Vec{axis.z,0,-axis.x}*8.f;
            nextPing=now;
            std::cout<<"Audio test beacon="<<beaconOn<<std::endl;
        }
        if (!muted && audio.available()) {
            auto playSound=[&](Cue cue,float gain,Vec source) {
                audio.mixer.start(cue,gain,source,listener);
                if (cue==Cue::shot) fireReflections(audio.mixer,listener,geometry);
            };
            footfalls(priorDepot,depot,playSound);
            soundEvents(previous,simulation.weapon(),listener,playSound);
            if (beaconOn && now>=nextPing) {
                audio.mixer.start(Cue::ring,.52f,beacon,listener);
                nextPing=now+std::chrono::milliseconds(950);
            }
            audio.update(listener);
        }
        last=now;
        renderer.draw(simulation.player(),client.right,client.bottom,pip,simulation.weapon(),simulation.score(),review,&depot,true,inspect);
        require(SwapBuffers(dc)!=FALSE,"SwapBuffers");
        ++frames;
        // Keep the desktop test from spinning at uncapped frame rates.
        std::this_thread::sleep_until(now+std::chrono::microseconds(8333));
        if (now-report>=std::chrono::seconds(2)) {
            auto p=simulation.player().feet;
            std::cout<<"Range frame="<<frames<<" size="<<client.right<<'x'<<client.bottom
                     <<" patrolTick="<<depot.units[0].phase<<" guardTick="<<depot.units[1].phase
                     <<" infantry="<<depot.active<<" waiting="<<depot.units[0].waiting
                     <<" patrolHits="<<depot.units[0].contacts<<" guardHits="<<depot.units[1].contacts<<" blocked="<<simulation.weapon().blocked<<" shots="<<simulation.weapon().shots<<" impacts="<<simulation.weapon().impacts
                     <<" eye="<<simulation.player().eye<<" lean="<<simulation.player().lean
                     <<" pip="<<pip<<" observing="<<simulation.player().observing<<" position="<<p.x<<','<<p.y<<','<<p.z<<std::endl;
            report=now;
        }
    }
    capture(window,false);
    std::cout<<"Range score shots="<<simulation.weapon().shots<<" hits="<<simulation.score().count
             <<" points="<<simulation.score().total<<std::endl;
    require(simulation.verify(),"Headless replay");
    std::sort(intervals.begin(),intervals.end());
    auto percentile=[&](double q) {
        return intervals.empty()?0.:intervals[std::size_t(std::ceil(intervals.size()*q))-1];
    };
    std::cout<<"Range ticks="<<simulation.ticks()<<" frames="<<frames
             <<" median_ms="<<percentile(.50)<<" p95_ms="<<percentile(.95)
             <<" p99_ms="<<percentile(.99)<<" peak_process_bytes="<<top::peak_resident_bytes()<<'\n';
    if (!frames) throw std::runtime_error("No displayed frames");
    std::cout<<"PASS headless 3D input replay\n";
}
} // namespace

int main() try {
    WNDCLASSW wc{};
    wc.style=CS_OWNDC;
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=events;
    wc.lpszClassName=L"OpenProjectRange";
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    require(RegisterClassW(&wc)!=0,"RegisterClass");
    RECT box{0,0,1280,720};
    require(AdjustWindowRect(&box,WS_OVERLAPPEDWINDOW,FALSE)!=FALSE,"AdjustWindowRect");
    auto window=CreateWindowExW(0,wc.lpszClassName,L"The Open Project / Ridge 01",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,box.right-box.left,box.bottom-box.top,
        nullptr,nullptr,wc.hInstance,nullptr);
    require(window!=nullptr,"CreateWindow");
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{};
    fmt.nSize=sizeof(fmt);
    fmt.nVersion=1;
    fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    fmt.iPixelType=PFD_TYPE_RGBA;
    fmt.cColorBits=32;
    fmt.cDepthBits=24;
    int format=ChoosePixelFormat(dc,&fmt);
    require(format && SetPixelFormat(dc,format,&fmt),"Pixel format");
    auto context=wglCreateContext(dc);
    require(context && wglMakeCurrent(dc,context),"OpenGL context");
    play(window,dc);
    wglMakeCurrent(nullptr,nullptr);
    wglDeleteContext(context);
    ReleaseDC(window,dc);
    DestroyWindow(window);
} catch(const std::exception& error) {
    ClipCursor(nullptr);
    std::cerr<<"FAIL Ridge 01: "<<error.what()<<std::endl;
    return 1;
}
