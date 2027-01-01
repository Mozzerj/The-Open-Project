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
#include "rescue_benchmark.hpp"
#include "shell.hpp"
#include "../game/ai/inspector.hpp"
#include "mission_progress.hpp"
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {
using namespace top::range;
using Clock = std::chrono::steady_clock;
Input controls;
bool oneRound=false,combatPace=false,slowWalk=false;
int playContext=1;
InventoryMenu inventoryMenu;
bool review=false, pip=true, muted=false;
bool manualSave=false;
bool cycleObserver=false,showScores=false;
bool reloadPreview=false,allowFlight=false,scriptPreview=false;
FreeCamera flight;
bind::Pickup leverPickup;
// Independent held levels prevent a late release after focus loss from
// commanding the opposite direction or cancelling the other device.
struct FlightLevels {bool up{},down{},left{},right{};};
FlightLevels keyboardLevels,deviceLevels;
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
    controls={};showScores=false;leverPickup={};keyboardLevels=deviceLevels={};
#ifdef TOP_SDL
    bind::hardware.dirty=true;
#endif
    bind::profile.clear();oneRound=combatPace=slowWalk=false;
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

void closeInventory() {
    inventoryMenu={};
    controls.use={};
    controls.transfer={};
    controls.cancelWork=true;
    SetCursor(nullptr);
}

void action(HWND window,bind::Op op,bool down,bool device=false,float steps=1) {
    auto& levels=device?deviceLevels:keyboardLevels;
    using O=bind::Op;
    auto set=[&](unsigned bit){if(down)controls.keys|=bit;else controls.keys&=~bit;};
    auto pulse=[&](unsigned bit){if(down)controls.keys|=bit;};
    if(op==O::cursor){capture(window,!captured);return;}
    if(op==O::stats){metrics=!metrics;return;}
    if(op==O::preview){reloadPreview=scriptPreview;return;}
    if(op==O::save){manualSave=shell::campaignSlot!=0;return;}
    if(!captured)return;
    switch(op) {
    case O::scoreboard:showScores=down;break;
    case O::give_up:if(down)controls.giveUp=true;break;
    case O::perception:cycleObserver=shell::preview;break;
    case O::forward:set(forward);break;
    case O::back:set(back);break;
    case O::left:set(left);break;
    case O::right:set(right);break;
    case O::sprint:set(sprint);break;
    case O::walk:slowWalk=down;break;
    case O::combat:combatPace=down;break;
    case O::crouch:case O::descend:set(crouch);break;
    case O::prone:set(prone);break;
    case O::lean_left:set(leanLeft);break;
    case O::lean_right:set(leanRight);break;
    case O::fine_left:set(fineLeft);break;
    case O::fine_right:set(fineRight);break;
    case O::stance_up:case O::stance_next:++controls.stanceSteps;break;
    case O::stance_down:case O::stance_prev:--controls.stanceSteps;break;
    case O::look:controls.freeLook=down;break;
    case O::jump:controls.vDown=down;if(!down)controls.vReleased=true;break;
    case O::rise:set(jump);break;
    case O::fly:if(allowFlight){flight.toggle();controls={};review=false;bind::profile.clear();}break;
    case O::faster:if(down)flight.scroll(steps);break;
    case O::slower:if(down)flight.scroll(-steps);break;
    case O::ready:controls.observing=false;pulse(toggleReady);break;
    case O::aim:
        if(inventoryMenu.selector.busy || controls.use.action!=Action::none){controls.use={};controls.cancelWork=true;}
        else controls.observing=!controls.observing;
        break;
    case O::focus:set(focusView);break;
    case O::fire:if(!down || !review){if(down)controls.fire=true;set(triggerHeld);}break;
    case O::reload:controls.reload=true;break;
    case O::quick_reload:controls.reload=true;pulse(dropReload);break;
    case O::mode:pulse(changeMode);break;
    case O::safety:pulse(changeSafety);break;
    case O::cycle:pulse(manualCycle);break;
    case O::inspect_mag:pulse(checkMag);break;
    case O::inspect_chamber:pulse(checkChamber);break;
    case O::zero_up:pulse(zeroUp);break;
    case O::zero_down:pulse(zeroDown);break;
    case O::zoom_in:pulse(zoomIn);break;
    case O::zoom_out:pulse(zoomOut);break;
    case O::backup:pulse(backupSight);break;
    case O::attachment:pulse(accessory);break;
    case O::deploy:pulse(restWeapon);break;
    case O::primary:controls.selectRifle=true;break;
    case O::sidearm:controls.observing=false;pulse(selectSide);break;
    case O::finder:controls.selectOptics=true;controls.observing=false;break;
    case O::release:controls.emergency=true;break;
    case O::inventory:case O::interact:{
        if(!down){controls.spaceHeld=false;return;}
        if(inventoryMenu.open){closeInventory();return;}
        auto& choice=inventoryMenu.selector;
        if(op==O::interact) {
            if(!inventoryMenu.canInteract || review)return;
            if(choice.busy || choice.action()!=Action::equipment) {
                if(!choice.busy){controls.use=choice.request();controls.spaceHeld=choice.action()>=Action::open && choice.action()<Action::dragPerson;}
                return;
            }
        }
        review=false;
        bool cancel=controls.cancelWork || choice.busy || choice.action()>=Action::open;
        unsigned posture=controls.keys & (prone|crouch|leanLeft|leanRight);
        controls={};controls.keys=posture;controls.cancelWork=cancel;
        inventoryMenu.open=true;SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));break;
    }
    case O::select:if(down)inventoryMenu.press();else inventoryMenu.release(controls,oneRound);break;
    case O::single:oneRound=down;break;
    case O::cancel:inventoryMenu.cancel();controls.use={};controls.transfer={};controls.cancelWork=true;break;
    case O::scroll_up:case O::scroll_down:inventoryMenu.scroll(op==O::scroll_up?120:-120);break;
    case O::previous:case O::next:{
        int delta=op==O::previous?120:-120;
        if(controls.spaceHeld)controls.fine+=delta;else if(!review)inventoryMenu.selector.wheel(delta);
        break;
    }
    case O::collective_up:levels.up=down;break;
    case O::collective_down:levels.down=down;break;
    case O::pedal_left:levels.left=down;break;
    case O::pedal_right:levels.right=down;break;
    case O::panel_cursor:controls.panelCursor=down;break;
    case O::panel_click:
        if(down && controls.panelCursor && inventoryMenu.canInteract &&
           inventoryMenu.selector.action()==Action::panelSwitch)controls.use=inventoryMenu.selector.request();
        break;
    case O::panel_bus:if(down)controls.drive.panel=Switch::bus;break;
    case O::panel_light:if(down)controls.drive.panel=Switch::light;break;
    case O::panel_up:if(down)controls.drive.panel=Switch::brighter;break;
    case O::panel_down:if(down)controls.drive.panel=Switch::dimmer;break;
    case O::map_in:if(down)controls.drive.panel=Switch::zoomIn;break;
    case O::map_out:if(down)controls.drive.panel=Switch::zoomOut;break;
    case O::map_orientation:if(down)controls.drive.panel=Switch::orient;break;
    case O::panel_ack:if(down)controls.drive.panel=Switch::ack;break;
    case O::hover:controls.drive.hover=true;break;
    case O::set_trim:controls.drive.setTrim=true;break;
    case O::force_trim:controls.drive.forceTrim=down;break;
    case O::clear_trim:controls.drive.clearTrim=true;break;
    case O::centre_view:controls.centreView=true;break;
    case O::view_left:controls.viewLeft=down;break;
    case O::view_right:controls.viewRight=down;break;
    case O::view_up:controls.viewUp=down;break;
    case O::view_down:controls.viewDown=down;break;
    case O::engine:controls.drive.ignition=true;break;
    case O::auto_pedal:controls.drive.trim=true;break;
    case O::stability:controls.drive.sas=true;break;
    case O::gear:controls.drive.range=true;break;
    case O::diff:controls.drive.lock=true;break;
    case O::pressure:controls.drive.pressure=true;break;
    case O::camera:controls.drive.camera=true;break;
    case O::review:
        review=down;
        if(down){controls.cancelWork|=inventoryMenu.selector.busy;controls.keys&=~triggerHeld;controls.fire=false;}
        break;
    case O::pip:pip=!pip;break;
    case O::mute:muted=!muted;break;
    case O::drill:controls.rescueDrill=true;break;
    case O::freeze:controls.toggleFreeze=!controls.toggleFreeze;break;
    case O::actors:controls.toggleInfantry=!controls.toggleInfantry;break;
    case O::injure:controls.testInjury=true;break;
    case O::reset:if(!shell::campaignSlot){inventoryMenu={};controls.keys=reset;SetCursor(nullptr);}break;
    default:break;
    }
    if(slowWalk || combatPace)controls.keys|=walkPace;else controls.keys&=~walkPace;
}

LRESULT CALLBACK events(HWND window,UINT msg,WPARAM key,LPARAM data) {
    if(msg==WM_SYSKEYDOWN && key==VK_RETURN && (data&(1L<<29))) {
        if(!(data&(1L<<30))) { fullscreen=!fullscreen; display(window); restart=true; }
        return 0;
    }
    if(msg==WM_KEYDOWN && key==VK_ESCAPE && !(data&(1L<<30))) {
        if(inventoryMenu.open){closeInventory();return 0;}
        capture(window,false);
        auto prompt=shell::worldPreview ? L"Yes   Close preview\nNo    Controls\nCancel   Resume" :
                                         L"Yes   Return to menu\nNo    Controls\nCancel   Resume";
        int choice=shell::player?MessageBoxW(window,prompt,L"Paused",MB_YESNOCANCEL|MB_DEFBUTTON3):IDYES;
        if(choice==IDYES)running=false;
        else {if(choice==IDNO)bind::editor(window);capture(window,true);restart=true;}
        return 0;
    }
    if(inventoryMenu.open && msg==WM_MOUSEMOVE) {
        RECT r{};GetClientRect(window,&r);Viewport view(r.right,r.bottom);
        inventoryMenu.pointer(short(LOWORD(data))-view.x,short(HIWORD(data))-view.y,r.right-2*view.x,r.bottom-2*view.y);
        return 0;
    }
    if(msg==WM_SYSKEYDOWN && key==VK_F4)return DefWindowProcW(window,msg,key,data);
    if(int vk=bind::button(msg,key,data)) {
        if(!captured && msg==WM_LBUTTONDOWN){capture(window,true);return 0;}
        if((msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN) && (data&(1L<<30)))return 0;
        auto& map=bind::profile;
        map.context=inventoryMenu.open?2|(playContext&16):flight.active?8:playContext;
        // Windows may combine notches or deliver partial ones. The bound action
        // supplies the direction, including when the player reversed the wheel.
        float steps=msg==WM_MOUSEWHEEL ? std::abs(float(GET_WHEEL_DELTA_WPARAM(key)))/WHEEL_DELTA : 1.f;
        auto emit=[&](bind::Op op,bool state){action(window,op,state,false,steps);};
        auto now=GetTickCount64();
        map.event(vk,!bind::released(msg),now,emit);
        if(vk==bind::wheelUp || vk==bind::wheelDown)map.event(vk,false,now,emit);
        return 0;
    }
    switch(msg) {
        case WM_SETFOCUS: focused=true; restart=true; return 0;
        case WM_KILLFOCUS: focused=false; capture(window,false); return 0;
        case WM_ENTERSIZEMOVE: capture(window,false); return 0;
        case WM_SIZE:
            if (key==SIZE_MINIMIZED) capture(window,false);
            else if (captured) capture(window,true);
            return 0;
        case WM_SETCURSOR:
            if(inventoryMenu.open){SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return TRUE;}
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
void benchmark(HWND window,gpu::Device& device,const data::Mission& mission) {
    device.measureWorld=true;
    Performance metricsLog(Capture::benchmark);
    std::ofstream results("Benchmark.csv");
    if(!results) throw std::runtime_error("Cannot write Benchmark.csv");
    results<<"phase,first_frame,frames,mean_ms,p95_ms,p99_ms,max_ms,over_33ms,end_z,mode,wall_ms,low_1pct,over_16ms,mission,requested_frames,ticks,active_actors,vehicles,objects,p50_ms,worst_consecutive_over_60hz,end_reason,survey_revision,tick_p50_ms,tick_p95_ms,tick_p99_ms\n";
    ShowWindow(window,SW_SHOW);
    UpdateWindow(window);
    uint64_t frame=0;
    {
        auto loadStart=Clock::now();
        BindingScope selected(mission.resolve());
        auto layout=mission.layout;
        Scene scene(layout);
        mission.prepare(scene);
        Presentation view(&device,scene.world,scene.collision,scene.mesh);
        std::cout<<"Scene ready mission="<<mission.id<<" survey="<<assets().surveyRevision
                 <<" setup_ms="<<millisecondsSince(loadStart)<<" render=1920x1080"<<std::endl;
        bool flying=false;
        std::vector<infantry::Body> bodies;
        std::vector<Streak> streaks;
        Clock::time_point previousStart{};
        auto phase=[&](Benchmark& run,const char* name,int count,auto advance,auto camera) {
            auto& state=run.state;
            auto& v=state.vehicles.truck;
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
                double spacing=previousStart==Clock::time_point{} ? -1. :
                    std::chrono::duration<double,std::milli>(now-previousStart).count();
                previousStart=now;
                advance(i);
                double sim=millisecondsSince(now);
                auto p=camera(i);
                view.draw(p,1920,1080,true,weaponView(state.weapon,state.inventory),state.score,false,
                          state.match.bodies(state.actors.view(),bodies),!flying && !p.riding && !p.seated,
                          state.contacts.view(),&state.inventory,&state.flight,state.objects,state.vehicles.enabled ? &v : nullptr,
                          &state.soil,{state.solarHour(scene.world,run.ticks)},state.vehicles.others,state.participantStreaks(streaks));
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
                                  times.back(),client,present,state.contacts.memory,&state.soil,spacing);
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
                   <<','<<"complete"
                   <<','<<assets().surveyRevision<<','<<tq(.5)<<','<<tq(.95)<<','<<tq(.99)<<std::endl;
            std::cout<<"Benchmark "<<name<<" mode="<<device.modeName()<<" mean_ms="<<mean<<" p99_ms="<<q(.99)<<" z="<<v.body.pose.o.z<<std::endl;
        };
        if(scene.world.response){
            Benchmark run(scene);
            RescueBenchmark pilot(run);
            for(const auto& leg:RescueBenchmark::phases){
                phase(run,leg.name,leg.frames,[&](int){pilot.tick();pilot.tick();},
                      [&](int){return pilot.camera();});
                if(!running)throw std::runtime_error("Rescue benchmark cancelled");
            }
            pilot.verify();
            std::cout<<"Rescue verified treatment, boarding, handover and next dispatch"<<std::endl;
        }else {
            Benchmark run(scene);
            auto& state=run.state;
            auto player=[&](int){return state.player;};
            auto idle=[&](int){run.step();run.step();};
            if(!scene.world.terrain.streamed) throw std::runtime_error("Release benchmark requires a streamed world");
            auto sweep=[&](int i){
                auto p=state.player;
                p.yaw+=i*infantry::pi/180;
                return p;
            };
            auto fixed=[](int){};
            phase(run,"ground_first",360,fixed,sweep);
            phase(run,"ground_repeat",360,fixed,sweep);
            flying=true;
            const int reach=island::activeMap().plan.half*3/4;
            const island::Flight route{"crossing",{0,-reach},{0,reach},350,960};
            auto fly=[&](int i){return island::flightView(route,i);};
            phase(run,"crossing_first",route.frames,fixed,fly);
            phase(run,"crossing_repeat",route.frames,fixed,fly);
            flying=false;
            phase(run,"live",360,idle,player);
            phase(run,"optics",120,idle,[&](int i){
                auto p=state.player;
                p.observing=true;
                p.yaw+=(i-60)*infantry::pi/720;
                return p;
            });
        }
        // Reset simulation and soil between trials. Share the loaded survey
        // and renderer so both trials use the same release assets.
        if(!scene.world.response)for(bool assisted:{false,true}) {
            if(!running) break;
            Benchmark run(scene);
            auto& v=run.state.vehicles.truck;
            phase(run,assisted?"assisted_board":"stock_board",176,[&](int i){
                run.board(i*2);
                run.board(i*2+1);
            },[&](int){return run.state.player;});
            phase(run,assisted?"assisted_drive":"stock_drive",600,[&](int){
                run.driveFrame(assisted);
            },[&](int){
                auto p=run.state.player;
                p.passengerEye=v.body.pose.o+Vec{0,5,-9};
                p.yaw=infantry::pi;
                p.pitch=-.42f;
                return p;
            });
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
void play(HWND window,HDC dc,[[maybe_unused]] const data::Library& library,const data::Mission& mission,bool test,shell::Menu* menu) {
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
    if(test) return benchmark(window,device,mission);
#ifdef TOP_PLAYER
    device.select(menu->playMode());
#endif
    auto resolve=&device;
#endif
    const auto framePeriod=menu?menu->options.framePeriod():shell::Options{}.framePeriod();
    bool stable=shell::player || lightingProbe(resolve);
    std::cout<<"Lighting comparison "<<(stable ? "PASS" : "REVIEW")<<std::endl;
    if(menu && !menu->continueLoading()) return;
    Scene scene(mission.layout);
    mission.prepare(scene);
    if(menu && !menu->continueLoading()) return;
    scene.world.preview=shell::preview;
    allowFlight=FreeCamera::allowed(shell::player,shell::preview,!shell::endpoint.empty(),mission.noclip);
    flight.maximum=FreeCamera::limitUnit*mission.flightMultiplier;
    if(shell::worldPreview) shell::worldPreview->position(flight,scene.world);
    scriptPreview=shell::preview && bool(mission.script);
    const bool host=shell::endpoint=="host";
    const bool canSave=shell::player && !shell::preview && (shell::endpoint.empty() || host);
    auto profile=mission.selectCampaign(scene.world,canSave && shell::campaignSlot ?
        std::to_string(shell::campaignSlot):"",host);
    Campaign campaign(profile,mission.id);
    MissionProgress progress(!campaign.enabled() && shell::player && !shell::preview &&
        (shell::endpoint.empty() || shell::endpoint=="host") ? mission.script.get() : nullptr);
    if(!progress.saved().empty()) scene.world.initialProgress=std::make_shared<const std::string>(progress.saved());
#ifdef TOP_VULKAN
    // Explicit desktop diagnostics reuse the benchmark terrain queries.
    device.measureWorld=!shell::player;
#endif
    LocalClient local(resolve,scene.world,scene.collision,scene.mesh,interactiveCapture(shell::player,metrics));
    auto& simulation=local.simulation;
    ai::Inspector inspector;
    cycleObserver=false;showScores=false;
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
    bind::profile.load(library.catalog);bind::profile.read();
#ifdef TOP_SDL
    if(std::any_of(mission.fleet.begin(),mission.fleet.end(),[](auto& entry){return bool(entry.config->aircraft);}))
        bind::hardware.update();
#endif
    focused=GetFocus()==window;
    capture(window,focused);
    Performance performance(interactiveCapture(shell::player,metrics));
    auto intervals=shell::player ? nullptr : std::make_unique<FrameHistory>();
    auto last=Clock::now();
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
            SetWindowTextW(window,L"The Open Project");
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
            last=now;
            restart=false;
            SetWindowTextW(window,L"The Open Project");
        } else if(intervals) {
            intervals->add(std::chrono::duration<double,std::milli>(now-last).count());
        }
        if(shell::preview && reloadPreview) {
            reloadPreview=false;
            try {
                // Re-read only declared sources. Layout and stock remain pinned.
                simulation.reloadPreview(scene.world,data::readProgram(library.catalog,top::content::selectProviders(library.catalog,library.catalog.lookup(mission.id,"mission"))));
                MessageBoxW(window,L"Scripts reloaded",L"Local preview",MB_OK);
            } catch(const std::exception& error) {
                MessageBoxW(window,shell::wide(error.what()).c_str(),L"Previous script retained",MB_ICONWARNING);
            }
            last=Clock::now();
            continue;
        }
        progress.publish(simulation.progress(),simulation.ticks()*.01);
        simulation.save(campaign,manualSave);
        manualSave=false;
        const auto& avatar=simulation.player();
        playContext=avatar.seated?4:1;
        auto aircraft=avatar.seated?simulation.currentVehicle():nullptr;
        if(aircraft && aircraft->spec().aircraft && aircraft->driving.owner==Store::player)playContext=32;
        bool wasFlying=controls.pilotMouse;
        controls.pilotMouse=playContext==32 && captured && !inventoryMenu.open && !flight.active;
        bind::Axes axes;
        if(controls.pilotMouse){
#ifdef TOP_SDL
            axes=bind::hardware.sample(bind::profile,std::chrono::duration<float>(now-last).count(),
                [&](bind::Op op,bool down){action(window,op,down,true);});
#endif
            controls.drive.collective=float(keyboardLevels.up || deviceLevels.up)-float(keyboardLevels.down || deviceLevels.down);
            controls.drive.pedal=float(keyboardLevels.right || deviceLevels.right)-float(keyboardLevels.left || deviceLevels.left);
            auto& rotor=aircraft->rotor;
            controls.drive.lever=leverPickup.sample(axes.leverSource,axes.values[bind::collectiveAxis],
                rotor.collective,controls.drive.collective!=0 || rotor.hover);
            controls.lookHorizontal=axes.values[bind::lookX]+controls.viewRight-controls.viewLeft;
            controls.lookVertical=axes.values[bind::lookY]+controls.viewUp-controls.viewDown;
        }else{
#ifdef TOP_SDL
            if(wasFlying)bind::hardware.release([&](bind::Op op,bool down){action(window,op,down,true);});
#else
            (void)wasFlying;
#endif
            keyboardLevels=deviceLevels={};
            controls.drive.collective=controls.drive.pedal=0;
            leverPickup={};controls.drive.lever=-1;
            controls.lookHorizontal=controls.lookVertical=0;
        }
        controls.drive.throttle=axes.values[bind::pitchAxis];
        controls.drive.steer=axes.values[bind::rollAxis];
        controls.stickYaw=axes.values[bind::pedalAxis];
        if(avatar.occupied() || avatar.boarding.portal>=0 || inventoryMenu.selector.busy) playContext|=16;
        bind::profile.poll(GetTickCount64(),[&](bind::Op op,bool state){action(window,op,state);});
        bool pending=simulation.actors().pending;
        Viewport view(client.right,client.bottom);
        local.showScores=showScores;
        local.frame(std::chrono::duration_cast<std::chrono::nanoseconds>(now-last),controls,
                    audio,muted,view.w,view.h,pip,review,&inventoryMenu,allowFlight ? &flight : nullptr);
        auto senses=simulation.previewSenses();
        if(cycleObserver && senses){
            auto& plan=simulation.definitions()->assets->perception;
            if(++senses->inspect>=int(plan.ids.size()))senses->inspect=-1;
            senses->traces.clear();
            inspector.refreshed=-1;
        }
        cycleObserver=false;
        if(senses && senses->inspect>=0){
            inspector.show(*senses,simulation.definitions()->assets->perception);
            local.presentation.meter(inspector);
        }else if(metrics && performance.ready()) local.presentation.meter(performance.overlay);
        else if(view.w>0 && view.h>0) local.missionStatus();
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
        // Charge any presentation wait against the cap. An expired deadline
        // never adds a second frame delay. Unlimited skips the software wait.
        if(framePeriod.count()) std::this_thread::sleep_until(now+framePeriod);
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
    const auto& id=shell::worldPreview ? shell::worldPreview->mission : menu.selectedMission()->id;
    data::Library library(menu.library->catalog,id,true,!shell::endpoint.empty());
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
            if(menu.device) {
                menu.device->releaseImages();
                menu.device->select(gpu::Device::Mode::eMailbox);
            }
#endif
            menu.inGame=false;
            if(fullscreen!=menu.options.full) {
                fullscreen=menu.options.full;
                display(menu.window);
            }
        }
    } cleanup{menu};
    play(menu.window,nullptr,library,mission,false,&menu);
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
    shell::player=true;
    if(argc>1 && std::string_view(argv[1])=="--world-preview") {
        // The CRT's narrow argv can lose characters in a Windows project path.
        int count=0;
        std::unique_ptr<wchar_t*,decltype(&LocalFree)> args(CommandLineToArgvW(GetCommandLineW(),&count),LocalFree);
        if(!args || count!=4 || argc!=4)
            throw std::runtime_error("Expected --world-preview <absolute build folder> <id>.explore");
        shell::worldPreview=top::creator::WorldPreview{args.get()[2],argv[3]};
    }
    std::filesystem::current_path(std::filesystem::path(shell::executable()).parent_path());
    return shell::Menu{}.run(events,[](HWND window,bool full) {
        fullscreen=full;
        display(window);
    },launch);
#else
    if(argc!=4) throw std::runtime_error("Run tests/Windows-Test.bat to stage the mission");
    const std::string mode=argv[1];
    const bool test=mode=="benchmark";
    if(!test && mode!="preview") throw std::runtime_error("Expected preview or benchmark");
    auto loadStart=Clock::now();
    data::Library index(argv[2],"",false,{},{},true);
    data::Library library(index.catalog,argv[3],true,false);
    if(test) std::cout<<"Catalogue ms="<<millisecondsSince(loadStart)<<std::endl;
    auto& mission=library.missions.at(argv[3]);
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
    play(window,dc,library,mission,test,nullptr);
#endif
} catch(const std::exception& error) {
    if(top::range::shell::player) MessageBoxW(nullptr,top::range::shell::wide(error.what()).c_str(),L"Unable to play",MB_ICONERROR);
    ClipCursor(nullptr);
    std::cerr<<"FAIL Ridge 01: "<<error.what()<<std::endl;
    return 1;
}
