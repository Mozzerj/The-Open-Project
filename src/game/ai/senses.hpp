// The package compiler builds immutable policies. The authority samples them
// without catalog lookups. Scripts and local inspection only see estimates.
#pragma once
#include "../../range/math.hpp"
#include "decision_types.hpp"
#include "navmesh.hpp"
#include <vector>
#include <array>
#include <string>
#include <cstdint>
namespace top::range::ai {
enum class Cue { shot,step,reload,impact,engine,door,crack,blast,speech,count };
constexpr const char* sounds[]={"shot","step","reload","impact","engine","door","crack","blast","speech"};
struct Policy {
    std::string id;
    float range=300,cone=120,edge=.32f,night=.025f,motion=.6f,prone=.45f,camouflage=1,foliage=.5f;
    float engineMask=.7f,ambientMask=.45f;
    float hearing=1,wall=.28f,mask=.55f,error=.18f,optics=3,injury=.65f;
    float acquisition=.85f,notice=.12f,detect=.35f,recognise=.62f,identify=.9f;
    float decay=.04f,uncertainty=1,reportQuality=.8f,voice=25,radio=2000,gesture=10;
    int reserve=2;
    int routine=20,alert=10,tracking=5,delay=50,capacity=32,burst=8;
    std::array<float,size_t(Cue::count)> reach{450,18,9,90,170,18,25,800,30};
    // Three authorable response shapes per stage, compiled once.
    enum Curve {linear,soft,strict};
    std::array<Curve,6> curves{};
    std::array<std::vector<float>,6> functions;
    float response(int stage,float x)const {
        x=saturate(x);
        auto& f=functions[stage];
        if(!f.empty()){
            float u=x*(f.size()-1);
            size_t a=std::min(size_t(u),f.size()-2);
            return std::lerp(f[a],f[a+1],u-a);
        }
        return curves[stage]==strict?x*x:curves[stage]==soft?std::sqrt(x):x;
    }
};
struct Plan {
    Decisions decisions;
    nav::Settings navigation;
    bool enabled{},inspect{},script{};
    float cell=64;
    std::vector<Policy> presets;
    std::vector<int> assignment,teams,groups,ids;
};
enum class Source { sight,noise,voice,gesture,radio,intercom,sensor };
struct Contact {
    // Private key is only used to associate evidence. Never sample a hidden
    // entity via it. Anonymous sounds have no actor key.
    int key{},stage{},team{},origin{};
    Source source{};
    Vec position{};
    int64_t seen{},shared=-1;
    float belief{},radius{};
    int cue=-1;
    bool operator==(const Contact&)const=default;
};
struct Report {
    int sender{},receiver{};
    int64_t due{};
    Contact evidence;
    bool operator==(const Report&)const=default;
};
struct Mind {
    std::vector<Contact> contacts;
    int64_t next{};
    int shots{},reloads{},step{},policy{},cursor{};
    int64_t lastScan=-1,nextReport{};
    bool operator==(const Mind&)const=default;
};
struct Stimulus {
    int kind{};
    Vec estimate;
    float strength{},radius{};
    int64_t time{};
    // Normalised inputs before the authored response and recognition stages.
    float signal{},transmission{},light{},mask{};
    bool operator==(const Stimulus&)const=default;
};
struct Knowledge {
    std::vector<Choice> choices;
    std::vector<nav::Route> routes;
    int roundDelay{};
    std::vector<Mind> minds;
    std::vector<Report> reports;
    std::vector<std::vector<Stimulus>> samples;
    int64_t now{};
    std::vector<unsigned> doors;
    int playerShots{},playerReloads{},playerStep{};
    bool operator==(const Knowledge&)const=default;
    static Contact aged(Contact c,const Policy& p,int64_t tick){
        float seconds=float(tick-c.seen)*.01f;
        c.belief*=p.response(4,1-p.decay*seconds);
        c.radius+=seconds*p.uncertainty;
        return c;
    }
};
}
