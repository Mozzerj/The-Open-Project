// animation.hpp uses this file to share body dimensions and medical tuning across characters.
// The shared Vec type expresses each hit region relative to its joint in the animated pose.
#pragma once
#include "bindings.hpp"
#include "math.hpp"
#include <array>

namespace top::range::infantry {
// Session-wide rig metrics keep the first-person pose, the world pose and
// hit testing in the same coordinate system. Patients own their own state.
struct Human {
    struct HitBox {Vec centre,radius;};
    std::array<HitBox,10> hit{{
        {{0.0f,0.0f,0.01f},{0.12f,0.148f,0.137f}},
        {{0.0f,0.504f,0.0f},{0.067f,0.045f,0.07f}},
        {{0.0f,0.22f,0.0f},{0.202f,0.26f,0.158f}},
        {{0.0f,0.0f,0.0f},{0.19f,0.13f,0.132f}},
        {{0.0f,-0.16f,0.0f},{0.082f,0.19f,0.085f}},
        {{0.0f,-0.17f,0.0f},{0.061f,0.18f,0.066f}},
        {{0.0f,0.0f,0.0f},{0.054f,0.057f,0.064f}},
        {{0.0f,-0.21f,0.0f},{0.096f,0.24f,0.104f}},
        {{0.0f,-0.21f,0.0f},{0.077f,0.22f,0.083f}},
        {{0.0f,-0.02f,0.04f},{0.073f,0.085f,0.137f}}}};
    struct Gait {
        bool enabled{};
        std::array<float,5> cycle{1.35f,1.72f,2.55f,1.12f,.84f},clearance{.065f,.115f,.18f,.08f,.035f};
        std::array<float,3> pace{1.65f,3.6f,6.4f};
        // Optional movement profile shared by controllers and visual contacts.
        float acceleration=29,brake=29,air=3.5f,reverse=1,strafe=1,crouched=1.8f;
        float response=.19f,turnLimit=0,plant=0,cameraBob=0,landingDip=0;
        bool patrolControls=false,patrolLow=false;
        float shift=.025f,hipTurn=.085f,brace=.36f;
        // Cosmetic skeleton updates only. Gameplay always uses the current pose.
        std::array<float,3> ranges{25,65,150};
        std::array<int,4> rates{60,30,15,8};
        int skinRate(float squared) const {
            for(int i=0;i<3;i++) if(squared<ranges[i]*ranges[i]) return rates[i];
            return rates[3];
        }
        float twist=.058f,slope=.42f;
        float sample(const std::array<float,5>& values,float speed,float bend,float prone) const {
            auto mix=[](float a,float b,float f){return a+(b-a)*saturate(f);};
            auto level=speed<pace[1]?mix(values[0],values[1],(speed-pace[0])/(pace[1]-pace[0])):
                                     mix(values[1],values[2],(speed-pace[1])/(pace[2]-pace[1]));
            return mix(mix(level,values[3],bend),values[4],prone);
        }
    };
    struct Chain {
        float upper,lower;
        float reach() const {return upper+lower;}
    };
    Chain arm{.344f,.344f},leg{.448f,.448f};
    float shoulderHalf=.202f,hipHalf=.105f,stature=1.794f,eyeHeight=1.68f;
    float stride=.59f,lift=.115f,bob=.029f,sway=.036f;
    float bloodLoss=1,fracturePain=.67f,tissuePain=.32f,collapse=.55f,recover=.68f,debtLimit=8;
    int recoveryTicks=100;
    std::array<int,5> treatment{250,350,300,500,300};
    float massKg=79,bootLength=.275f,bootWidth=.12f;
    float patrolYaw{},guardYaw=-.48f,stanceWidth=.23f,scanScale=1;
    int strideTicks=50,steps=12;
    Vec patrol{-2.35f,0,6.6f},guard{2.35f,0,13.55f},casualty{1.94f,0,17.53f};
    Gait gait;
};
inline const Human& person() {
    static const Human fixture{};
    return installed && installed->person ? *installed->person : fixture;
}
}
