// Exercise the same profile and device path used by the desktop flight panel.
// Define TOP_SDL and link SDL3 for virtual devices and timing on a build host.
#include "../src/range/flight_devices.hpp"
#include "../src/range/free_camera.hpp"
#include "../src/content/catalog.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace top::range::bind;

// Check detached camera motion without requiring graphics or a running mission.
static void cameraControls() {
    using namespace top::range;
    FreeCamera fly;
    fly.toggle();
    Player source{};
    source.pitch=source.yaw=0;
    Input move{forward,100,-50};
    const auto& view=fly.advance(source,move,.05f);
    assert(std::abs(view.yaw-.11f)<.0001f && std::abs(view.pitch-.055f)<.0001f);
    assert(!move.mx && !move.my && std::abs(infantry::length(view.camera()-source.camera())-.25f)<.0001f);
    auto start=view.camera();
    move.keys=forward|right|sprint;
    fly.advance(source,move,.05f);
    assert(std::abs(infantry::length(view.camera()-start)-.75f)<.0001f);
    fly.scroll(1);
    assert(std::abs(fly.speed-6)<.0001f);
    fly.scroll(-.25f);
    fly.scroll(-.75f);
    assert(std::abs(fly.speed-5)<.0001f);
    fly.scroll(2);
    assert(std::abs(fly.speed-7.2f)<.0001f);
    fly.maximum=5000*FreeCamera::limitUnit;
    fly.scroll(100);
    assert(fly.speed==100000);
    fly.scroll(-100);
    assert(fly.speed==1);
}

int main(){
    cameraControls();
    top::content::Catalog catalog;
    catalog.load("assets/package.json");
    for(auto& path:top::content::manifests("assets/Packages")) catalog.load(path);
    catalog.compile();
    Profile p;p.load(catalog);
    for(auto& a:p.rows)for(auto k:a.keys)assert(!p.conflicts(a,k));
    auto key=[&](int context,int vk,Op op){
        p.context=context;int fired=0;
        auto emit=[&](Op received,bool down){assert(op==received);fired+=down;};
        p.event(vk,true,10,emit);p.event(vk,false,30,emit);assert(fired==1);
    };
    key(32,16,Op::collective_up);key(4,16,Op::sprint);key(32,'Z',Op::collective_down);
    key(32,numEnter,Op::camera);key(32,'X',Op::hover);key(48,'X',Op::release);
    key(32,'W',Op::forward);key(32,'V',Op::force_trim);
    key(8,wheelUp,Op::faster);key(8,wheelDown,Op::slower);
    key(32,'Y',Op::panel_cursor);key(32,'H',Op::panel_ack);
    key(32,'N',Op::map_orientation);key(32,'L',Op::panel_light);
    Calibration c;
    assert(c.valid() && c.apply(.01f,false)==0 && c.apply(-1,true)==0 && c.apply(1,true)==1);
    c.invert=true;assert(c.apply(1,false)==-1 && c.apply(-1,true)==1);
    c.centre=c.low;assert(!c.valid());
    MouseStick mouse;
    mouse.tick({},100,-100,false);assert(mouse.pitch>0 && mouse.roll>0);
    float deflection=mouse.pitch;
    mouse.tick({},100,100,true);assert(mouse.pitch>0 && mouse.pitch<deflection);
    MouseSettings pref;pref.mode=1;
    mouse.tick(pref,0,0,false);deflection=mouse.pitch;
    for(int i=0;i<200;i++)mouse.tick(pref,0,0,false);
    assert(mouse.pitch==deflection);
    pref.mode=2;mouse.tick(pref,100,100,false);assert(!mouse.roll && !mouse.pitch);
    Pickup pickup;
    assert(pickup.sample(12,.1f,.6f,false)<0);
    assert(pickup.sample(12,.61f,.6f,false)==.61f);
    assert(pickup.sample(12,.8f,.6f,true)<0);
    assert(pickup.sample(12,.81f,.6f,false)<0);
    assert(pickup.sample(12,.59f,.6f,false)==.59f);
    assert(pickup.sample(22,.8f,.6f,false)<0);
    namespace fs=std::filesystem;
    using Clock=std::chrono::steady_clock;
    auto path=fs::temp_directory_path()/("sar-controls-"+std::to_string(Clock::now().time_since_epoch().count()));
    std::ofstream(path)<<"280\ncore.controls.collective_up 82 0 1 0 0 0\ncore.controls.collective_down 89 0 1 0 0 0\n";
    p.read(path.string());
    key(32,16,Op::collective_up);key(32,'Y',Op::collective_down);
    p.pilot.mouse=pref;
    p.pilot.assignments.push_back({"device","core.controls.axis.cyclic_pitch",0});
    p.save(path.string());Profile copy;copy.load(catalog);copy.read(path.string());fs::remove(path);
    assert(copy.pilot.mouse.mode==2 && copy.pilot.assignments.size()==1);
#ifdef TOP_SDL
    Devices test;test.update();assert(test.ready);
    SDL_VirtualJoystickDesc desc{};
    desc.version=sizeof(desc);desc.type=SDL_JOYSTICK_TYPE_FLIGHT_STICK;
    desc.naxes=5;desc.nbuttons=12;desc.nhats=1;
    auto first=SDL_AttachVirtualJoystick(&desc);assert(first);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
    auto second=SDL_AttachVirtualJoystick(&desc);assert(second);
    test.update();
    auto device=[&](unsigned instance){
        for(auto& d:test.list)if(d.instance==instance)return d;
        throw std::runtime_error("No virtual device");
    };
    auto stick=device(first),pad=device(second);
    p.pilot.assignments={{stick.key,"core.controls.axis.cyclic_pitch",1},
        {stick.key,"core.controls.axis.cyclic_roll",0},{stick.key,"core.controls.axis.collective",2},
        {pad.key,"core.controls.axis.pedals",0},{stick.key,"core.controls.hover",2},
        {stick.key,"core.controls.view_left",0,SDL_HAT_LEFT}};
    SDL_SetJoystickVirtualAxis(stick.stick,0,22000);
    SDL_SetJoystickVirtualAxis(stick.stick,2,32767);
    SDL_SetJoystickVirtualAxis(pad.stick,0,-32768);
    SDL_SetJoystickVirtualButton(stick.stick,2,false);
    SDL_SetJoystickVirtualHat(stick.stick,0,SDL_HAT_LEFT);
    int pressCount=0;bool held=false;
    auto send=[&](Op op,bool down){if(op==Op::hover)pressCount+=down;if(op==Op::view_left)held=down;};
    auto result=test.sample(p,.01f,send);
    assert(result.values[rollAxis]>.4f && result.values[collectiveAxis]==1 && result.values[pedalAxis]==-1);
    assert(held && pressCount==0);
    SDL_SetJoystickVirtualButton(stick.stick,2,true);
    test.sample(p,.01f,send);
    assert(pressCount==1);
    std::vector<double> times;
    for(int i=0;i<10000;i++){
        auto start=Clock::now();
        test.sample(p,.01f,send);
        times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
    }
    std::sort(times.begin(),times.end());
    std::cout<<"two virtual devices microseconds median "<<times[4999]<<" p95 "<<times[9499]<<" p99 "<<times[9899]<<std::endl;
    assert(pressCount==1);
    SDL_DetachVirtualJoystick(first);
    result=test.sample(p,.01f,send);
    assert(!held && !result.leverSource && result.values[rollAxis]==0 && result.values[pedalAxis]==-1);
    desc.type=SDL_JOYSTICK_TYPE_FLIGHT_STICK;
    auto third=SDL_AttachVirtualJoystick(&desc);assert(third && third!=first);
    result=test.sample(p,.01f,send);
    assert(result.leverSource==third);
    SDL_DetachVirtualJoystick(second);SDL_DetachVirtualJoystick(third);
#endif
    std::cout<<"Flight input passed\n";
}
