// Win32 player and the calibration panel share this SDL joystick adapter.
// Rebuild hardware bindings on profile or device changes only.
#pragma once
#include "controls.hpp"
#ifdef TOP_SDL
#include <SDL3/SDL.h>
namespace top::range::bind {
struct Device {
    SDL_Joystick* stick{};
    unsigned instance{};
    std::string key,name;
    int axes{},buttons{},hats{};
    float raw(int i) const {
        auto v=SDL_GetJoystickAxis(stick,i);
        return v/(v<0?32768.f:32767.f);
    }
    bool held(int i,int mask) const {
        return mask?(SDL_GetJoystickHat(stick,i)&mask)!=0:SDL_GetJoystickButton(stick,i);
    }
};
struct Devices {
    struct Link {
        Device device;
        Assignment mapping;
        Axis axis=axisCount;
        Op op=Op::count;
        int gesture=press;
        float filtered{};
        bool first=true,down=false;
    };
    std::vector<Device> list;
    std::vector<Link> active;
    unsigned version=0,revision=0;
    bool ready=false,attempted=false,dirty=true;
    std::string error;
    Devices()=default;
    Devices(const Devices&)=delete;
    ~Devices(){
        for(auto& d:list)SDL_CloseJoystick(d.stick);
        if(ready)SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    }
    void attach(SDL_JoystickID id){
        if(std::any_of(list.begin(),list.end(),[&](auto& d){return d.instance==id;}))return;
        auto* p=SDL_OpenJoystick(id);
        if(!p){error=SDL_GetError();return;}
        char guid[33]{};
        SDL_GUIDToString(SDL_GetJoystickGUID(p),guid,sizeof(guid));
        std::string key=guid;
        // Serial distinguishes identical devices. Without a serial fall
        // back to connection order for otherwise identical hardware.
        if(auto serial=SDL_GetJoystickSerial(p)){
            constexpr char hex[]="0123456789abcdef";
            for(;*serial;++serial){auto c=static_cast<unsigned char>(*serial);key+=hex[c>>4];key+=hex[c&15];}
        }
        auto base=key;
        for(int n=2;std::any_of(list.begin(),list.end(),[&](auto& d){return d.key==key;});++n)
            key=base+"-"+std::to_string(n);
        auto name=SDL_GetJoystickName(p);
        list.push_back({p,id,key,name?name:"Controller",SDL_GetNumJoystickAxes(p),SDL_GetNumJoystickButtons(p),SDL_GetNumJoystickHats(p)});
        dirty=true;++version;
    }
    void update(){
        if(!attempted){
            attempted=true;
            ready=SDL_InitSubSystem(SDL_INIT_JOYSTICK);
            if(!ready){error=SDL_GetError();return;}
            int n=0;
            auto ids=SDL_GetJoysticks(&n);
            for(int i=0;i<n;i++)attach(ids[i]);
            SDL_free(ids);
        }
        if(!ready)return;
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_EVENT_JOYSTICK_ADDED)attach(event.jdevice.which);
            if(event.type==SDL_EVENT_JOYSTICK_REMOVED){
                std::erase_if(list,[&](auto& d){
                    if(d.instance!=event.jdevice.which)return false;
                    SDL_CloseJoystick(d.stick);return true;
                });
                dirty=true;++version;
            }
        }
    }
    void rebuild(const Profile& p){
        active.clear();dirty=false;revision=p.revision;
        for(auto& d:list)for(auto& a:p.pilot.assignments)if(d.key==a.device){
            for(auto& c:p.channelsById)if(a.action==c.id && a.index<d.axes && !a.hat)
                active.push_back({d,a,c.axis});
            for(auto& r:p.rows)if(a.action==r.id && (r.contexts&32) && a.index<(a.hat?d.hats:d.buttons))
                active.push_back({d,a,axisCount,r.op,r.original.how});
        }
    }
    template<class Send> void release(Send send){
        for(auto& l:active)if(l.down && l.gesture==hold)send(l.op,false);
        active.clear();dirty=true;
    }
    template<class Send>
    Axes sample(const Profile& p,float dt,Send send){
        update();
        if(dirty || p.revision!=revision){
            release(send);
            rebuild(p);
        }
        Axes out;
        for(auto& l:active){
            auto& a=l.mapping;
            if(l.axis==axisCount){
                bool held=l.device.held(a.index,a.hat);
                if(held!=l.down && (l.gesture==hold || (held && !l.first)))send(l.op,held);
                l.first=false;
                l.down=held;
                continue;
            }
            auto& t=a.tune;
            float x=t.apply(l.device.raw(a.index),l.axis==collectiveAxis);
            if(l.first || t.filter==0)l.filtered=x;
            else l.filtered+=(x-l.filtered)*(1-std::exp(-dt/t.filter));
            l.first=false;
            if(l.axis==collectiveAxis)out.leverSource=l.device.instance;
            auto& v=out.values[l.axis];
            if(l.axis==collectiveAxis || std::abs(l.filtered)>std::abs(v))v=l.filtered;
        }
        return out;
    }
};
inline Devices hardware;
}
#endif
