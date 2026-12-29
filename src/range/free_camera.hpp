// The Windows preview and diagnostic client drive this detached view.
// Reuse Player's projection axes and input bindings without ticking a character.
#pragma once
#include "player.hpp"

namespace top::range {
struct FreeCamera {
    Player view{};
    // Existing mission limits are multiples of 20 m/s, independent of launch speed.
    static constexpr float limitUnit=20,lookRate=.0011f;
    float speed=5,maximum=25*limitUnit;
    bool active{},starting{};

    static bool allowed(bool playerBuild,bool preview,bool multiplayer,bool mission=false) {
        return !multiplayer && (!playerBuild || preview || mission);
    }
    void toggle() {
        starting=active=!active;
    }
    void scroll(float notches) {
        speed=std::clamp(speed*std::pow(1.2f,notches),1.f,maximum);
    }
    const Player& advance(const Player& source,Input& input,float seconds) {
        if(starting) {
            // Use the resolved view, including a passenger or external camera.
            view={};
            view.eye=0;
            view.feet=source.camera();
            auto d=source.gaze();
            view.yaw=std::atan2(d.x,-d.z);
            view.pitch=std::asin(std::clamp(d.y,-1.f,1.f));
            starting=false;
        }
        view.yaw=std::remainder(view.yaw+input.mx*lookRate,6.2831853f);
        view.pitch=std::clamp(view.pitch-input.my*lookRate,-1.5707f,1.5707f);
        input.mx=input.my=0;
        auto axis=[&](unsigned positive,unsigned negative){
            return float(bool(input.keys&positive))-float(bool(input.keys&negative));
        };
        Vec direction=view.gaze()*axis(forward,back)+view.lateral()*axis(right,left)
                     +Vec{0,axis(jump,crouch),0};
        float magnitude=infantry::length(direction);
        float rate=std::min(maximum,speed*((input.keys&sprint) ? 3.f : 1.f));
        if(magnitude>.0001f)
            view.feet=view.feet+direction*(rate*std::min(seconds,.1f)/magnitude);
        return view;
    }
};
}
