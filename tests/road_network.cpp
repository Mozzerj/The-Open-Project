// Fast public survey regression. The native section and span reader handles
// these fixtures exactly as it handles a compiled map, without a graphics device.
#include "../src/range/road_paint.hpp"
#include <iostream>
#include <sstream>

using top::range::RoadNetwork;
static void require(bool ok,const char* label) {
    if(!ok) throw std::runtime_error(label);
}
static void rejects(auto run) {
    try {run();} catch(const std::runtime_error&) {return;}
    throw std::runtime_error("Malformed route record was accepted");
}

// Decode the same two vertex fields as ridge.vert, then evaluate the
// centre of a diagonal after interpolation. No signed-distance fold.
static void checkPaint() {
    RoadNetwork r;
    r.sections.push_back({5,.3f,0,3,0,.6f,1,1,0});
    auto add=[&](const char* line){std::istringstream in(line);r.span(in,16384);};
    add("0 -8198.167 -9457.841 0 -8204 -9423 0");
    add("0 10 8 0 10 32 0");
    add("0 10 32 0 25 42 0");
    add("0 0 8 0 18 8 0");
    add("0 17 37 0 31 37 0");
    auto compare=[&](float x,float z,float step) {
        auto hit=r.at(x,z);
        require(hit.span>=0,"Missing fixture span");
        top::range::RoadPaint paint(r,hit.span,x,z,step,2,4);
        float side=0,along=0;
        for(float delta:{-.5f*step,.5f*step}) {
            float g,b;
            paint.corner(delta,delta,g,b);
            bool cap=g<=-256;
            float span=std::floor(-g/256);
            require(std::floor(-g)-span*256==67,"Road materials changed");
            float shoulder=cap ? std::floor(b)/256 : (-g-std::floor(-g))*10;
            require(std::abs(shoulder-.12f)<.002f,"Incorrect shoulder width");
            side+=.5f*(cap ? (b-std::floor(b)-.5f)*256 : b);
            if(cap) along+=.5f*(-g-std::floor(-g)-.5f)*256;
        }
        if(paint.both) along=std::abs(along)*.125f-(std::floor(paint.tag/256)-1)/32;
        float d=paint.half*std::hypot(side,std::max(0.f,along));
        require(std::abs(d-hit.distance)<.014f,"Road paint continued past the end");
        require((d<=2.8f)==(hit.column>=0),"Driveway and contact disagree");
    };
    add("0 55 100 0 55 105 0");
    add("0 64 64 0 64 88 0");
    add("0 64 88 0 88 88 0");
    // The corner (67,86) is outside the first span, inside the second.
    float g,b;
    top::range::RoadPaint turn(r,6,66,85,2,2,4);
    turn.corner(1,1,g,b);
    require(std::abs(b*turn.half-r.at(67,86).distance)<.001f,"Inside bend left a grass notch");
    compare(55,102.5f,16);
    compare(55,100,16);
    compare(55,105,16);
    for(float step:{2.f,4.f,8.f,16.f}) {
        compare(-8205,-9419,step); // oblique end beyond the shoulder
        compare(-8204,-9421,step); // still on the cap
        compare(-8198,-9460,step); // other end
        compare(10,8,step); compare(10,32,step); compare(17.5f,37,step);
        compare(10,20,step); compare(8,34,step);
    }
}

int main() try {
    checkPaint();
    RoadNetwork road;
    struct Column {bool defined=false;} columns[26]{};
    for(int i=0;i<3;++i) columns[i].defined=true;
    auto section=[&](const char* line){
        std::istringstream in(line);
        road.section(in,columns);
    };
    auto margin=[&](const char* line){std::istringstream in(line); road.margin(in);};
    auto wear=[&](const char* line){std::istringstream in(line); road.wear(in);};
    auto span=[&](const char* line){std::istringstream in(line); road.span(in,1024);};
    rejects([&]{section("41 1 0 4 0 0 A B C");});
    rejects([&]{section("6 1 0 4 0 0 A B Z");});
    section("6 1 .035 4 .5 .8 A B C");
    margin("2 1 0 3 1 ruts .2");
    rejects([&]{span("0 0 0 5 0 12 5");});
    wear(".05 2 .5 .2 .4 15 .01 .5");
    rejects([&]{span("0 0 0 5 0 12 5");});
    rejects([&]{span("0 0 0 5 0 12 5 1.1 .3");});
    span("0 0 0 5 0 12 5 .8 .3");
    rejects([&]{wear(".02 2 .4 0 0");});
    rejects([&]{span("0 0 12 5 0 24 5 .3 .4 taper 1");});
    rejects([&]{span("0 0 12 5 0 24 5 .3 .4 taper 1 -.3");});
    rejects([&]{span("0 0 12 5 0 24 5 .3 .4 taper 1 0 unknown");});
    span("0 0 12 5 0 24 5 .3 .4 taper 1 0");
    require(road.at(1,6).taper==1 && road.at(1,12).height==5-.035f,"Existing profile changed");
    require(road.at(1,18).height==5-.035f*.5f && road.at(6,18).drain==-.4f,"Junction shoulder taper");
    require(road.at(1,24).height==5 && road.cut(1,24)==0 && road.at(6,24).height==5 &&
            road.at(6,24).drain==0,"Ditch or rut continued into mouth");
    require(road.cut(1,18)>0 && road.cut(1,12)>0,"Wheel grooves disappeared");
    section("4 0 .09 5 .4 .4 A B C");
    span("1 0 24 5 12 24 5 taper 0 1");
    require(road.at(0,24).height==5 && road.at(12,25).height==5-.09f,
            "Joining span lost its independent profile");
    section("40 2 0 10 0 .7 A B C");
    rejects([&]{span("2 0 0 1 0 0 2");});
    rejects([&]{span("2 0 0 1 0 129 1");});
    rejects([&]{span("2 1000 0 1 1100 0 1");});
    span("2 -128 64 2 0 64 2");
    rejects([&]{margin("2 1 0 3 1");});
    require(road.at(-64,64).height==2,"Signed bucket lookup at 64 m boundary");
    while(road.sections.size()<64) section("4 0 0 1 0 0 A B C");
    rejects([&]{section("4 0 0 1 0 0 A B C");});
    std::cout<<"PASS route sections and spans\n";
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
