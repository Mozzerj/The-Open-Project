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
    float arm=.344f,leg=.448f,stride=.59f,lift=.115f,bob=.029f,sway=.036f;
    float bloodLoss=1,fracturePain=.67f,tissuePain=.32f,collapse=.55f,recover=.68f,debtLimit=8;
    int recoveryTicks=100;
    std::array<int,5> treatment{250,350,300,500,300};
    float massKg=79,bootLength=.275f,bootWidth=.12f;
    float patrolYaw{},guardYaw=-.48f,stanceWidth=.23f,scanScale=1;
    int strideTicks=50,steps=12;
    Vec patrol{-2.35f,0,6.6f},guard{2.35f,0,13.55f},casualty{1.94f,0,17.53f};
};
inline const Human& person() {
    static const Human fixture{};
    return installed && installed->person ? *installed->person : fixture;
}
}
