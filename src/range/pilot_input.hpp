// The package compiler names analogue channels. Settings stores hardware
// calibration locally. No device IDs or SDL objects enter simulation state.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <istream>
#include <ostream>
#include <string>
#include <vector>
namespace top::range::bind {
enum Axis {pitchAxis,rollAxis,pedalAxis,collectiveAxis,lookX,lookY,axisCount};
inline constexpr const char* channels[]={"pitch","roll","pedals","collective","look_x","look_y"};
struct Channel {std::string id;Axis axis;};
struct Calibration {
    float low=-1,centre=0,high=1,dead=.04f,curve=.3f,saturation=1,gain=1,filter=0;
    bool invert=false;
    bool valid() const {
        return low>=-1 && high<=1 && centre-low>=.01f && high-centre>=.01f &&
               dead>=0 && saturation<=1 && saturation-dead>=.01f &&
               curve>=0 && curve<=1 && gain>=.01f && gain<=5 && filter>=0 && filter<=1;
    }
    float apply(float raw,bool lever) const {
        float x=std::clamp((raw-centre)/(raw<centre?centre-low:high-centre),-1.f,1.f);
        if(invert)x=-x;
        float distance=lever?(1+x)*.5f:std::abs(x);
        float u=std::clamp((distance-dead)/(saturation-dead),0.f,1.f);
        float y=std::min(1.f,gain*u*(1-curve+curve*u*u));
        return lever?y:std::copysign(y,x);
    }
};
struct Assignment {
    std::string device,action;
    int index{},hat{}; // Axis or button index. Hat directions use a nonzero mask.
    Calibration tune{};
};
struct MouseSettings {
    int mode=0; // relative, virtual stick, camera
    float horizontal=.003f,vertical=.003f,returnRate=6;
    bool invertX=false,invertY=false;
    bool valid() const {return mode>=0 && mode<=2 && horizontal>0 && vertical>0 &&
        horizontal<=.1f && vertical<=.1f && returnRate>=.1f && returnRate<=50;}
};
struct PilotSettings {
    MouseSettings mouse;
    std::vector<Assignment> assignments;
    void write(std::ostream& f) const {
        auto& m=mouse;
        f<<"@flight1 "<<m.mode<<' '<<m.horizontal<<' '<<m.vertical<<' '<<m.returnRate<<' '<<m.invertX<<' '<<m.invertY<<'\n';
        for(auto& a:assignments){
            auto& t=a.tune;
            f<<a.device<<' '<<a.action<<' '<<a.index<<' '<<a.hat<<' '<<t.low<<' '<<t.centre<<' '<<t.high
             <<' '<<t.dead<<' '<<t.curve<<' '<<t.saturation<<' '<<t.gain<<' '<<t.filter<<' '<<t.invert<<'\n';
        }
    }
    void read(std::istream& f){
        MouseSettings m;
        if(!(f>>m.mode>>m.horizontal>>m.vertical>>m.returnRate>>m.invertX>>m.invertY) || !m.valid())return;
        assignments.clear();mouse=m;
        Assignment a;
        auto& t=a.tune;
        while(f>>a.device>>a.action>>a.index>>a.hat>>t.low>>t.centre>>t.high>>t.dead>>t.curve>>t.saturation>>t.gain>>t.filter>>t.invert)
            if(t.valid() && a.index>=0 && a.hat>=0 && a.hat<=15)assignments.push_back(a);
    }
};
struct Axes {
    float values[axisCount]{0,0,0,-1,0,0};
    unsigned leverSource{};
};
// A reconnected lever must meet or cross the simulated lever before takeover.
struct Pickup {
    unsigned source{};
    float previous{};
    bool active{};
    float sample(unsigned id,float value,float current,bool keyboard){
        if(!id || keyboard){*this={};return -1;}
        if(source!=id){active=false;previous=value;source=id;}
        if(std::abs(value-current)<=.025f || (previous-current)*(value-current)<=0)active=true;
        previous=value;
        return active?value:-1;
    }
};
struct MouseStick {
    float pitch{},roll{};
    void tick(const MouseSettings& m,int x,int y,bool looking){
        if(m.mode==2){*this={};return;}
        float decay=m.mode==0?std::exp(-.01f*m.returnRate):1;
        pitch=std::clamp(pitch*decay+(looking?0:y*m.vertical*(m.invertY?1:-1)),-1.f,1.f);
        roll=std::clamp(roll*decay+(looking?0:x*m.horizontal*(m.invertX?-1:1)),-1.f,1.f);
    }
};
}
