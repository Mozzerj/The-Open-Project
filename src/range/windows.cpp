// Build.bat and the diagnostic harness share Win32 input, rendering and session teardown.
// It uses Win32 for the event loop and LocalClient for gameplay.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "client.hpp"
#include "scene.hpp"
#include "lighting_probe.hpp"
#include "../peak_memory.hpp"
#include "audio_windows.hpp"
#include "performance.hpp"
#include "benchmark.hpp"
#include "shell.hpp"
#include "mission_progress.hpp"
#include <stdexcept>
#include <thread>

namespace {
using namespace top::range;
using Clock = std::chrono::steady_clock;
Input controls;
int stanceWheel{};
InventoryMenu inventoryMenu;
bool review=false, pip=true, muted=false;
bool manualSave=false;
bool reloadPreview=false,allowFlight=false,scriptPreview=false;
FreeCamera flight;
bool running=true, focused=false, captured=false, restart=true;

bool fullscreen=true,metrics=false;
struct Viewport {
    int w,h,x,y;
    Viewport(int width,int height):w(width),h(height),x(0),y(0) {
#ifdef TOP_VULKAN
        if(fullscreen) {
            int dw=std::min(width,height*16/9),dh=std::min(height,width*9/16);
            x=(width-dw)/2;
            y=(height-dh)/2;
            w=1920; h=1080;
        }
#endif
    }
};
void display(HWND window) {
    MONITORINFO monitor{};
    monitor.cbSize=sizeof(monitor);
    if(!GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor)) return;
    auto r=fullscreen ? monitor.rcMonitor : monitor.rcWork;
    int w=r.right-r.left,h=r.bottom-r.top;
    if(!fullscreen) {
        r.left+=(w-std::min(w,1280))/2;
        r.top+=(h-std::min(h,720))/2;
        w=std::min(w,1280); h=std::min(h,720);
    }
    SetWindowLongPtrW(window,GWL_STYLE,(fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW) |
                      (IsWindowVisible(window) ? WS_VISIBLE : 0));
    SetWindowPos(window,HWND_TOP,r.left,r.top,w,h,SWP_FRAMECHANGED);
}
void require(bool ok,const char* operation) {
    if (!ok) throw std::runtime_error(std::string(operation)+" failed, Win32 "+std::to_string(GetLastError()));
}

void capture(HWND window,bool enabled) {
    bool cancel=controls.cancelWork || controls.spaceHeld || inventoryMenu.open || inventoryMenu.selector.busy;
    controls={};
    stanceWheel=0;
    controls.cancelWork=cancel;
    inventoryMenu={};
    review=false;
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

void closeInventory() {
    inventoryMenu={};
    controls.use={};
    controls.transfer={};
    controls.cancelWork=true;
    SetCursor(nullptr);
}

LRESULT CALLBACK events(HWND window,UINT msg,WPARAM key,LPARAM data) {
    if(msg==WM_SYSKEYDOWN && key==VK_RETURN && (data&(1L<<29))) {
        if(!(data&(1L<<30))) { fullscreen=!fullscreen; display(window); restart=true; }
        return 0;
    }
    if(shell::campaignSlot && msg==WM_KEYDOWN && key==VK_F11) {
        if(!(data&(1L<<30))) manualSave=true;
        return 0;
    }
    if(scriptPreview && (msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) && key==VK_F10) {
        if(!(data&(1L<<30))) reloadPreview=true;
        return 0;
    }
    if(msg==WM_KEYDOWN && key==VK_F3) {
        if(!(data&(1L<<30))) metrics=!metrics;
        return 0;
    }
    if(allowFlight && captured && msg==WM_KEYDOWN && key==VK_F2) {
        if(!(data&(1L<<30))) {
            flight.toggle();
            controls={};
            inventoryMenu={};
            stanceWheel=0;
            review=false;
            SetCursor(nullptr);
        }
        return 0;
    }
    if(flight.active && captured) {
        // Keep focus, cursor capture, raw mouse motion and system shortcuts
        // on their normal paths. No gameplay actions share these key presses.
        if(msg==WM_MOUSEWHEEL) {
            flight.scroll(short(HIWORD(key))/float(WHEEL_DELTA));
            return 0;
        }
        if(msg==WM_RBUTTONDOWN || msg==WM_LBUTTONDOWN) return 0;
        if((msg==WM_KEYDOWN || msg==WM_KEYUP) && key!=VK_ESCAPE && key!=VK_TAB && key!='M') {
            unsigned bit=key==VK_SPACE ? unsigned(jump) : key_for(key);
            if(msg==WM_KEYDOWN) controls.keys|=bit;
            else controls.keys&=~bit;
            return 0;
        }
    }
    if (inventoryMenu.open) {
        switch(msg) {
            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP: {
                RECT r{};
                GetClientRect(window,&r);
                Viewport view(r.right,r.bottom);
                inventoryMenu.pointer(short(LOWORD(data))-view.x,short(HIWORD(data))-view.y,
                                      r.right-2*view.x,r.bottom-2*view.y);
                if(msg==WM_LBUTTONDOWN) {
                    inventoryMenu.press();
                } else if(msg==WM_LBUTTONUP) inventoryMenu.release(controls,(key&MK_SHIFT)!=0);
                return 0;
            }
            case WM_MOUSEWHEEL:
                inventoryMenu.scroll(short(HIWORD(key)));
                return 0;
            case WM_RBUTTONDOWN:
                inventoryMenu.cancel();
                controls.use={};
                controls.transfer={};
                controls.cancelWork=true;
                return 0;
            case WM_KEYDOWN:
                if(key=='X' && !(data&(1L<<30))) controls.emergency=true;
                controls.keys|=key_for(key)&(prone|crouch|leanLeft|leanRight);
                if(!(data&(1L<<30)) && (key=='I' || key==VK_ESCAPE)) {
                    closeInventory();
                } else if(key==VK_TAB) capture(window,false);
                else if(key==VK_F8 && !(data&(1L<<30))) controls.testInjury=true;
                else if(key==VK_F9 && !shell::campaignSlot) { inventoryMenu={}; controls.keys=reset; SetCursor(nullptr); }
                return 0;
            case WM_SETCURSOR:
                if(LOWORD(data)==HTCLIENT) {
                    SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));
                    return TRUE;
                }
                break;
        }
    }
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
        case WM_MOUSEWHEEL:
            if(captured && controls.spaceHeld) { controls.fine+=short(HIWORD(key)); return 0; }
            if(captured && !review && (LOWORD(key)&MK_CONTROL)) {
                stanceWheel+=short(HIWORD(key));
                controls.stanceSteps+=stanceWheel/WHEEL_DELTA;
                stanceWheel%=WHEEL_DELTA;
            } else if(captured && !review) inventoryMenu.selector.wheel(short(HIWORD(key)));
            return 0;
        case WM_RBUTTONDOWN:
            if(inventoryMenu.selector.busy || controls.use.action!=Action::none) {
                controls.use={};
                controls.cancelWork=true;
            } else controls.observing=captured;
            return 0;
        case WM_RBUTTONUP: controls.observing=false; return 0;
        case WM_SETCURSOR:
            if (captured && LOWORD(data)==HTCLIENT) { SetCursor(nullptr); return TRUE; }
            break;
        case WM_INPUT: {
            RAWINPUT raw{};
            UINT bytes=sizeof(raw);
            if (captured && !inventoryMenu.open && GetRawInputData(reinterpret_cast<HRAWINPUT>(data),RID_INPUT,
                    &raw,&bytes,sizeof(RAWINPUTHEADER))==sizeof(raw) &&
                    raw.header.dwType==RIM_TYPEMOUSE && !(raw.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)) {
                controls.mx+=std::clamp(int(raw.data.mouse.lLastX),-2048,2048);
                controls.my+=std::clamp(int(raw.data.mouse.lLastY),-2048,2048);
            }
            break;
        }
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            if(key==VK_MENU && !(data&(1L<<24))) {
                controls.freeLook=msg==WM_SYSKEYDOWN && captured && !inventoryMenu.open;
                return 0;
            }
            if(key==VK_F4 || !controls.freeLook) break;
            return events(window,msg==WM_SYSKEYDOWN ? WM_KEYDOWN : WM_KEYUP,key,data);
        case WM_KEYDOWN:
            if (key==VK_ESCAPE && !(data&(1L<<30))) {
                capture(window,false);
                if(!shell::player || MessageBoxW(window,L"Leave this session and return to the menu?",
                    L"Paused",MB_YESNO|MB_DEFBUTTON2)==IDYES) running=false;
                else { capture(window,true); restart=true; }
            }
            if (captured && (key=='I' || (key==VK_SPACE && inventoryMenu.canInteract && !review)) && !(data&(1L<<30))) {
                auto& choice=inventoryMenu.selector;
                if(key==VK_SPACE && (choice.busy || choice.action()!=Action::equipment)) {
                    if(!choice.busy) {
                        controls.use=choice.request();
                        controls.spaceHeld=choice.action()>=Action::open && choice.action()<Action::dragPerson;
                    }
                    return 0;
                }
                review=false;
                bool cancel=controls.cancelWork || choice.busy || choice.action()>=Action::open;
                unsigned posture=controls.keys & (prone|crouch|leanLeft|leanRight);
                controls={};
                controls.keys=posture;
                controls.cancelWork=cancel;
                inventoryMenu.open=true;
                SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));
                return 0;
            }
            if ((data&(1L<<30))==0 && key==VK_TAB) capture(window,!captured);
            if (captured) {
                if(!(data&(1L<<30))) controls.keys|=key_for(key);
                if (!(data&(1L<<30))) {
                    if (key=='G') controls.drive.range=true;
                    if (key=='L') controls.drive.lock=true;
                    if (key=='H') controls.drive.pressure=true;
                    if (key=='C') controls.drive.camera=true;
                    if (key=='V') controls.vDown=true;
                    if (key=='1' || key=='2') {
                        controls.selectRifle=key=='1';
                        controls.selectOptics=key=='2';
                    }
                    if (key=='T') { review=true; controls.cancelWork=inventoryMenu.selector.busy || controls.cancelWork; }
                    if (key=='R') controls.reload=true;
                    if (key=='M') {
                        muted=!muted;
                        std::cout<<"Audio muted="<<muted<<std::endl;
                    }
                    if (key=='P') pip=!pip;
                    if (key=='X') controls.emergency=true;
                    if (key==VK_F5) controls.rescueDrill=true;
                    if (key==VK_F6) controls.toggleFreeze=!controls.toggleFreeze;
                    if (key==VK_F7) controls.toggleInfantry=!controls.toggleInfantry;
                    if (key==VK_F8) controls.testInjury=true;
                    if (key==VK_F9 && !shell::campaignSlot) controls.keys|=reset;
                }
            }
            return 0;
        case WM_KEYUP:
            if(key==VK_SPACE) controls.spaceHeld=false;
            if(key==VK_MENU) controls.freeLook=false;
            if(key=='V' && controls.vDown) { controls.vDown=false; controls.vReleased=true; }
            if(key==VK_CONTROL) stanceWheel=0;
            if (key=='T') review=false;
            controls.keys&=~key_for(key);
            return 0;
        case WM_CLOSE: running=false; return 0;
        case WM_ERASEBKGND: return TRUE;
        case WM_DESTROY: running=false; return 0;
    }
    return DefWindowProcW(window,msg,key,data);
}

#ifndef TOP_VULKAN
PROC resolve(const char* symbol) {
    auto fn=wglGetProcAddress(symbol);
    auto address=reinterpret_cast<std::intptr_t>(fn);
    if (address>=-1 && address<=3)
        fn=GetProcAddress(GetModuleHandleW(L"opengl32.dll"),symbol);
    return fn;
}

#endif
#ifdef TOP_VULKAN
void benchmark(HWND window,gpu::Device& device,const data::Library& library,const data::Mission* release) {
    device.measureWorld=true;
    Performance metricsLog(Capture::benchmark);
    std::ofstream results("Benchmark.csv");
    if(!results) throw std::runtime_error("Cannot write Benchmark.csv");
    results<<"phase,first_frame,frames,mean_ms,p95_ms,p99_ms,max_ms,over_33ms,end_z,mode,wall_ms,low_1pct,over_16ms,mission,requested_frames,ticks,active_actors,vehicles,objects,p50_ms,worst_consecutive_over_60hz,end_reason,survey_revision,tick_p50_ms,tick_p95_ms,tick_p99_ms\n";
    ShowWindow(window,SW_SHOW);
    UpdateWindow(window);
    uint64_t frame=0;
    for(int pass=0;pass<(release ? 1 : 3) && running;++pass) {
        const auto& mission=release ? *release : library.missions.at(library.diagnostic(pass==0?"default":"benchmark"));
        auto loadStart=Clock::now();
        BindingScope selected(mission.resolve());
        auto layout=mission.layout;
        bool assisted=pass==1;
        Scene scene(layout);
        mission.prepare(scene);
        Benchmark run(scene);
        auto& state=run.state;
        auto& v=state.vehicles.truck;
        Presentation view(&device,scene.world,scene.collision,scene.mesh);
        std::cout<<"Scene ready mission="<<mission.id<<" survey="<<assets().surveyRevision
                 <<" setup_ms="<<millisecondsSince(loadStart)<<" render=1920x1080"<<std::endl;
        bool flying=false;
        auto phase=[&](const char* name,int count,auto advance,auto camera,bool stopAtFinish=false) {
            metricsLog.startPhase();
            const int requested=count,initialTicks=run.ticks;
            int consecutive=0,worst=0;
            std::vector<double> times,ticks;
            ticks.reserve(2*count);
            times.reserve(count);
            double elapsed=0;
            auto phaseStart=Clock::now();
            for(int i=0;i<count && running;++i) {
                MSG event{};
                while(PeekMessageW(&event,nullptr,0,0,PM_REMOVE)) {
                    TranslateMessage(&event);
                    DispatchMessageW(&event);
                }
                if(!running) return;
                RECT rect{};
                GetClientRect(window,&rect);
                if(!rect.right || !rect.bottom) throw std::runtime_error("Benchmark window minimised");
                Viewport port(rect.right,rect.bottom);
                resetWorkStats();
                workStats.frame=++frame;
                vehicleStepMs=0;
                auto now=Clock::now();
                advance(i);
                double sim=millisecondsSince(now);
                auto p=camera(i);
                view.draw(p,1920,1080,true,weaponView(state.weapon,state.inventory),state.score,false,
                          state.actors.view(),!flying && !p.seated,{},&state.inventory,&state.flight,state.objects,state.vehicles.enabled ? &v : nullptr,
                          &state.soil,{scene.world.daylight.sample(run.ticks)},state.vehicles.others);
                double client=millisecondsSince(now);
                auto swap=Clock::now();
                view.present(rect.right,rect.bottom,port.x,port.y);
                double present=millisecondsSince(swap);
                times.push_back(millisecondsSince(now));
                elapsed+=times.back();
                consecutive=times.back()>1000./60 ? consecutive+1 : 0;
                worst=std::max(worst,consecutive);
                ticks.insert(ticks.end(),workStats.tickMs,workStats.tickMs+workStats.timed);
                metricsLog.record(view,&v,0,state.objects.size(),sim,1920,1080,frame,
                                  times.back(),client,present,state.contacts.memory,&state.soil);
                if(stopAtFinish && v.body.pose.o.z>=170) break;
            }
            if(times.empty()) return;
            count=int(times.size());
            double wall=millisecondsSince(phaseStart);
            double mean=elapsed/count;
            if(int(ticks.size())!=run.ticks-initialTicks)
                throw std::runtime_error("Benchmark tick count mismatch");
            std::sort(times.begin(),times.end());
            std::sort(ticks.begin(),ticks.end());
            auto tq=[&](double f){return ticks.empty() ? -1. : ticks[size_t(std::ceil(f*ticks.size()))-1];};
            int tail=(count+99)/100;
            double slow=0;
            for(int i=1;i<=tail;++i) slow+=times[count-i];
            auto q=[&](double f) { return times[size_t(std::ceil(f*count))-1]; };
            results<<name<<','<<frame-count+1<<','<<count<<','<<mean<<','<<q(.95)<<','<<q(.99)
                   <<','<<times.back()<<','<<std::count_if(times.begin(),times.end(),[](double t){return t>1000./30;})
                   <<','<<v.body.pose.o.z<<','<<device.modeName()<<','<<wall<<','<<1000*tail/slow
                   <<','<<std::count_if(times.begin(),times.end(),[](double t){return t>1000./60;})
                   <<','<<mission.id<<','<<requested<<','<<ticks.size()<<','<<(state.actors.active?state.actors.size():0)
                   <<','<<state.vehicles.size()<<','<<state.objects.size()<<','<<q(.50)<<','<<worst
                   <<','<<(stopAtFinish ? (v.body.pose.o.z>=170?"finish":"limit") : "complete")
                   <<','<<assets().surveyRevision<<','<<tq(.5)<<','<<tq(.95)<<','<<tq(.99)<<std::endl;
            std::cout<<"Benchmark "<<name<<" mode="<<device.modeName()<<" mean_ms="<<mean<<" p99_ms="<<q(.99)<<" z="<<v.body.pose.o.z<<std::endl;
        };
        auto player=[&](int){return state.player;};
        auto idle=[&](int){run.step();run.step();};
        if(release) {
            if(!scene.world.terrain.streamed) throw std::runtime_error("Release benchmark requires a streamed world");
            auto sweep=[&](int i){
                auto p=state.player;
                p.yaw+=i*infantry::pi/180;
                return p;
            };
            auto fixed=[](int){};
            phase("ground_first",360,fixed,sweep);
            phase("ground_repeat",360,fixed,sweep);
            flying=true;
            const int reach=island::activeMap().plan.half*3/4;
            const island::Flight route{"crossing",{0,-reach},{0,reach},350,960};
            auto fly=[&](int i){return island::flightView(route,i);};
            phase("crossing_first",route.frames,fixed,fly);
            phase("crossing_repeat",route.frames,fixed,fly);
            flying=false;
            phase("live",360,idle,player);
        } else if(layout==Scene::Layout::grid) {
            auto grid=[&](bool active) {
                Input in;
                in.toggleInfantry=state.actors.active!=active;
                run.step(in);
                run.step();
            };
            phase("empty",120,[&](int){grid(false);},player);
            phase("infantry",180,[&](int){grid(true);},player);
        } else {
            if(assisted) {
                // Compare identical moving views. Warm both slots outside each sample.
                using Mode=gpu::Device::Mode;
                auto sweep=[&](int i){
                    auto p=state.player;
                    p.yaw+=i*infantry::pi/180;
                    return p;
                };
                auto fixed=[](int){};
                for(auto mode:{Mode::eFifo,Mode::eMailbox,Mode::eImmediate}) {
                    if(!device.supports(mode)) continue;
                    device.select(mode);
                    phase("warm",12,fixed,sweep);
                    phase("pacing",360,fixed,sweep);
                }
                device.offscreen=true;
                phase("warm",12,fixed,sweep);
                phase("pacing",360,fixed,sweep);
                device.offscreen=false;
                device.select(Mode::eMailbox);
                phase("forest",180,idle,[&](int i){auto p=state.player;p.yaw+=i*infantry::pi/90;return p;});
                phase("optics",120,idle,[&](int){auto p=state.player;p.observing=true;return p;});
            } else {
                // Match the pre-boarding ticks on a fresh copy of the scene.
                for(int i=0;i<600;++i) run.step();
            }
            phase(assisted ? "boarding" : "stock_boarding",176,[&](int i){run.board(i*2);run.board(i*2+1);},player);
            auto chase=[&](int){
                auto p=state.player;
                p.passengerEye=v.body.pose.o+Vec{0,5,-9};
                p.yaw=infantry::pi;
                p.pitch=-.42f;
                return p;
            };
            auto drive=[&](int){
                for(int tick=0;tick<2;++tick) run.drive(assisted,assisted,assisted,koivu::road);
            };
            phase(assisted ? "departure" : "stock_departure",200,drive,chase);
            phase(assisted ? "track" : "stock_track",3200,drive,chase,true);
            if(assisted) phase("ruts",180,idle,[&](int i){
                auto p=chase(i);
                p.passengerEye={0,5,-155+i*1.6f};
                return p;
            });
        }
        if(running && pass==2 && scene.world.terrain.streamed) {
            flying=true;
            for(const auto& route:island::activeMap().plan.flights) {
                if(!running) break;
                phase(route.name.c_str(),route.frames,[](int){},
                      [&](int i){return island::flightView(route,i);});
            }
        }
        if(!running) throw std::runtime_error("Benchmark cancelled. Partial logs retained.");
    }
    results.close();
    if(!results || !frame) throw std::runtime_error("Incomplete Benchmark.csv");
    metricsLog.finish();
    device.device.waitIdle();
    device.feedback();
    std::cout<<"Benchmark complete"<<std::endl;
}
#endif
void play(HWND window,HDC dc,[[maybe_unused]] const data::Library& library,const data::Mission& mission,bool test,shell::Menu* menu,[[maybe_unused]] bool release) {
#ifndef TOP_VULKAN
    if(test) throw std::runtime_error("Benchmark requires Vulkan");
#else
    (void)dc;
    DEVMODEW monitor{};
    monitor.dmSize=sizeof(monitor);
    if(EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&monitor))
        std::cout<<"Primary display nominal Hz="<<monitor.dmDisplayFrequency<<std::endl;
#ifdef TOP_PLAYER
    auto& device=menu->graphics();
#else
    gpu::Device device(window);
#endif
    if(test) return benchmark(window,device,library,release ? &mission : nullptr);
    auto resolve=&device;
#endif
    bool stable=shell::player || lightingProbe(resolve);
    std::cout<<"Lighting comparison "<<(stable ? "PASS" : "REVIEW")<<std::endl;
    if(menu && !menu->continueLoading()) return;
    Scene scene(mission.layout);
    mission.prepare(scene);
    if(menu && !menu->continueLoading()) return;
    scene.world.preview=shell::preview;
    allowFlight=FreeCamera::allowed(shell::player,shell::preview,!shell::endpoint.empty(),mission.noclip);
    flight.maximum=FreeCamera::normal*mission.flightMultiplier;
    scriptPreview=shell::preview && bool(mission.script);
    const bool host=shell::endpoint=="host";
    const bool canSave=shell::player && !shell::preview && (shell::endpoint.empty() || host);
    auto profile=mission.selectCampaign(scene.world,canSave && shell::campaignSlot ?
        std::to_string(shell::campaignSlot):"",host);
    Campaign campaign(profile,mission.id);
    MissionProgress progress(!campaign.enabled() && shell::player && !shell::preview &&
        (shell::endpoint.empty() || shell::endpoint=="host") ? mission.script.get() : nullptr);
    if(!progress.saved().empty()) scene.world.initialProgress=std::make_shared<const std::string>(progress.saved());
    LocalClient local(resolve,scene.world,scene.collision,scene.mesh,interactiveCapture(shell::player,metrics));
    auto& simulation=local.simulation;
    simulation.resume(campaign);
    if(menu && !menu->continueLoading()) return;
    if(shell::duplicateSlot && campaign.enabled()) {
        auto target=std::to_string(shell::campaignSlot%9+1);
        simulation.duplicate(campaign,mission.id,(host?"host-":"solo-")+target);
        MessageBoxW(window,(L"Copied to slot "+shell::wide(target)).c_str(),L"Campaign",MB_OK);
        return;
    }
#ifdef TOP_NETWORK
    if(!shell::endpoint.empty()) simulation.network=std::make_unique<lan::Session>(library,mission,shell::endpoint);
#endif
    scene.mesh.clear();
    scene.mesh.shrink_to_fit();
    Audio audio;
    std::cout<<"Audio "<<(audio.available() ? "XAudio2 ready (stereo)" : "unavailable, continuing silently")<<std::endl;
    RAWINPUTDEVICE mouse{1,2,0,window};
    require(RegisterRawInputDevices(&mouse,1,sizeof(mouse))!=FALSE,"Raw mouse");
    if(menu) {
        if(!menu->continueLoading()) return;
        menu->inGame=true;
    } else {
        ShowWindow(window,SW_SHOW);
        UpdateWindow(window);
    }
    focused=GetFocus()==window;
    capture(window,focused);
    Performance performance(interactiveCapture(shell::player,metrics));
    auto intervals=shell::player ? nullptr : std::make_unique<FrameHistory>();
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
            if(shell::endpoint.empty()) WaitMessage();
            else {
                Input idle;
                auto now=Clock::now();
                require(simulation.pump(std::chrono::duration_cast<std::chrono::nanoseconds>(now-last),idle),"LAN tick");
                last=now;
                simulation.save(campaign);
                progress.publish(simulation.progress(),simulation.ticks()*.01);
                Sleep(5);
            }
            continue;
        }
        performance.enable(metrics);
        auto now=Clock::now();
        if (restart) {
            last=report=now;
            restart=false;
            SetWindowTextW(window,L"The Open Project  /  RIDGE 01  /  1 rifle  /  2 rangefinder  /  RMB aim  /  LMB fire  /  R reload  /  Space interact  /  V tap jump, hold climb  /  I inventory  /  F6 freeze  /  F7 soldiers  /  T scores  /  M mute  /  Tab releases mouse");
        } else if(intervals) {
            intervals->add(std::chrono::duration<double,std::milli>(now-last).count());
        }
        if(shell::preview && reloadPreview) {
            reloadPreview=false;
            try {
                // Re-read only declared sources. Layout and stock remain pinned.
                simulation.reloadPreview(scene.world,data::readProgram(library.catalog,library.catalog.lookup(mission.id,"mission")));
                MessageBoxW(window,L"Scripts reloaded",L"Local preview",MB_OK);
            } catch(const std::exception& error) {
                MessageBoxW(window,shell::wide(error.what()).c_str(),L"Previous script retained",MB_ICONWARNING);
            }
            last=report=Clock::now();
            continue;
        }
        progress.publish(simulation.progress(),simulation.ticks()*.01);
        simulation.save(campaign,manualSave);
        manualSave=false;
        bool pending=simulation.actors().pending;
        Viewport view(client.right,client.bottom);
        local.frame(std::chrono::duration_cast<std::chrono::nanoseconds>(now-last),controls,
                    audio,muted,view.w,view.h,pip,review,&inventoryMenu,allowFlight ? &flight : nullptr);
        if(metrics && performance.ready()) local.presentation.meter(performance.overlay);
        double interval=std::chrono::duration<double,std::milli>(now-last).count();
        last=now;
        const auto& actors=simulation.actors();
        if(actors.pending && !pending)
            std::cout<<"Infantry return pending. Step away from their positions."<<std::endl;
        auto beforePresent=profileStart();
#ifdef TOP_VULKAN
        local.presentation.present(client.right,client.bottom,view.x,view.y);
#else
        require(SwapBuffers(dc)!=FALSE,"SwapBuffers");
#endif
        ++frames;
        if(profiling) performance.frame(local,view.w,view.h,frames,interval,
            std::chrono::duration<double,std::milli>(beforePresent-now).count(),
            std::chrono::duration<double,std::milli>(Clock::now()-beforePresent).count());
        // FIFO already paces the queue. Limit free-running work without
        // imposing a second sleep on a synchronised display.
#ifdef TOP_VULKAN
        if(device.mode!=gpu::Device::Mode::eFifo)
#endif
            std::this_thread::sleep_until(now+std::chrono::microseconds(8333));
        if (!shell::player && now-report>=std::chrono::seconds(2)) {
            auto p=simulation.player().feet;
            const infantry::Soldier absent{};
            const auto& patrol=actors.size()>0?actors.at(0):absent;
            const auto& guard=actors.size()>1?actors.at(1):absent;
            std::cout<<"Range frame="<<frames<<" size="<<client.right<<'x'<<client.bottom
                     <<" patrolTick="<<patrol.phase<<" guardTick="<<guard.phase
                     <<" infantry="<<actors.active<<" waiting="<<patrol.waiting
                     <<" patrolHits="<<patrol.contacts<<" guardHits="<<guard.contacts<<" blocked="<<simulation.weapon().blocked<<" shots="<<simulation.weapon().shots<<" impacts="<<simulation.contacts().endSequence()
                     <<" eye="<<simulation.player().eye<<" lean="<<simulation.player().lean
                     <<" pip="<<pip<<" observing="<<simulation.player().observing<<" position="<<p.x<<','<<p.y<<','<<p.z<<std::endl;
            report=now;
        }
    }
    performance.finish();
    capture(window,false);
    std::cout<<"Range score shots="<<simulation.weapon().shots<<" hits="<<simulation.score().count
             <<" points="<<simulation.score().total<<std::endl;
    if(shell::player) {
        simulation.save(campaign,true);
        campaign.finish();
        progress.publish(simulation.progress(),simulation.ticks()*.01,true);
        return;
    }
    require(simulation.verify(),"Headless replay");
    std::cout<<"Range ticks="<<simulation.ticks()<<" frames="<<frames
             <<" median_ms="<<intervals->percentile(.50)<<" p95_ms="<<intervals->percentile(.95)
             <<" p99_ms="<<intervals->percentile(.99)
             <<" reduced_light_frames="<<local.presentation.omittedLightFrames()
             <<" dropped_voices="<<audio.mixer.droppedVoices()<<" peak_process_bytes="<<top::peak_resident_bytes()<<'\n';
    if (!frames) throw std::runtime_error("No displayed frames");
    std::cout<<"PASS headless 3D input replay\n";
}

#ifdef TOP_PLAYER
void launch(shell::Menu& menu) {
    const auto& options=menu.options;
    const auto& id=menu.ids.at(menu.selected);
    // Only online sessions with a different roster need a specialised catalogue.
    std::unique_ptr<data::Library> online;
    if(!shell::endpoint.empty() && !menu.library->catalog.lookup(id,"mission").get("network_roster").empty())
        online=std::make_unique<data::Library>("assets/package.json",options.mods?"Mods":"",true,options.disabled,id);
    auto& library=online ? *online : *menu.library;
    auto& mission=library.missions.at(id);
    BindingScope selected(mission.resolve(options.landscape ? float(shell::Options::distances[options.landscape]) : 0));
    running=true;
    flight={};
    allowFlight=scriptPreview=reloadPreview=manualSave=false;
    pip=options.scope; muted=options.mute; metrics=options.stats;
    struct ReturnToMenu {
        shell::Menu& menu;
        ~ReturnToMenu() {
            capture(menu.window,false);
            controls={};
            RAWINPUTDEVICE mouse{1,2,RIDEV_REMOVE,nullptr};
            RegisterRawInputDevices(&mouse,1,sizeof(mouse));
#ifdef TOP_VULKAN
            if(menu.device) menu.device->releaseImages();
#endif
            menu.inGame=false;
            if(fullscreen!=menu.options.full) {
                fullscreen=menu.options.full;
                display(menu.window);
            }
        }
    } cleanup{menu};
    play(menu.window,nullptr,library,mission,false,&menu,false);
}
#else
struct DesktopWindow {
    HWND window{};
    HDC dc{};
    HGLRC context{};
    DesktopWindow()=default;
    DesktopWindow(const DesktopWindow&)=delete;
    DesktopWindow& operator=(const DesktopWindow&)=delete;
    ~DesktopWindow() {
#ifndef TOP_VULKAN
        if(context) {
            wglMakeCurrent(nullptr,nullptr);
            wglDeleteContext(context);
        }
        if(dc) ReleaseDC(window,dc);
#endif
        if(window) DestroyWindow(window);
    }
};
#endif
} // namespace

int main(int argc,char** argv) try {
    SetProcessDPIAware();
#if defined(_MSC_FULL_VER) && !defined(TOP_PLAYER)
    std::cout<<"Compiler MSVC "<<_MSC_FULL_VER<<" architecture=x64"<<std::endl;
#endif
#ifdef TOP_PLAYER
    (void)argc; (void)argv;
    shell::player=true;
    std::filesystem::current_path(std::filesystem::path(shell::executable()).parent_path());
    return shell::Menu{}.run(events,[](HWND window,bool full) {
        fullscreen=full;
        display(window);
    },launch);
#else
    std::string scene=argc>1 ? argv[1] : "";
    const bool release=scene=="benchmark-release";
    if(release && argc!=4) throw std::runtime_error("Expected release manifest and mission");
    const bool test=release || scene=="benchmark";
    const char* manifest=release ? argv[2] : "assets/package.json";
    auto loadStart=Clock::now();
    data::Library library(manifest,!test && !std::filesystem::is_regular_file(manifest)?"Mods":"",true);
    if(test) std::cout<<"Catalogue ms="<<millisecondsSince(loadStart)<<std::endl;
    auto id=release ? std::string(argv[3]) : library.diagnostic(scene);
    auto& mission=library.missions.at(id);
    BindingScope selected(test ? Snapshot{} : mission.resolve());
    WNDCLASSW wc{};
    wc.style=CS_OWNDC;
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=events;
    wc.lpszClassName=L"OpenProjectRange";
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    require(RegisterClassW(&wc)!=0,"RegisterClass");
    RECT box{0,0,1280,720};
    require(AdjustWindowRect(&box,WS_OVERLAPPEDWINDOW,FALSE)!=FALSE,"AdjustWindowRect");
    DesktopWindow desktop;
    auto& [window,dc,context]=desktop;
    window=CreateWindowExW(0,wc.lpszClassName,L"The Open Project / Ridge 01",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,box.right-box.left,box.bottom-box.top,
        nullptr,nullptr,wc.hInstance,nullptr);
    require(window!=nullptr,"CreateWindow");
    display(window);
#ifndef TOP_VULKAN
    dc=GetDC(window);
    require(dc!=nullptr,"GetDC");
    PIXELFORMATDESCRIPTOR fmt{};
    fmt.nSize=sizeof(fmt);
    fmt.nVersion=1;
    fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    fmt.iPixelType=PFD_TYPE_RGBA;
    fmt.cColorBits=32;
    fmt.cDepthBits=24;
    int format=ChoosePixelFormat(dc,&fmt);
    require(format && SetPixelFormat(dc,format,&fmt),"Pixel format");
    context=wglCreateContext(dc);
    require(context && wglMakeCurrent(dc,context),"OpenGL context");
#endif
    play(window,dc,library,mission,test,nullptr,release);
#endif
} catch(const std::exception& error) {
    if(top::range::shell::player) MessageBoxW(nullptr,top::range::shell::wide(error.what()).c_str(),L"Unable to play",MB_ICONERROR);
    ClipCursor(nullptr);
    std::cerr<<"FAIL Ridge 01: "<<error.what()<<std::endl;
    return 1;
}
