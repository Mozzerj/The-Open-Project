// Fast public survey regression. The native section and span reader handles
// these fixtures exactly as it handles a compiled map, without a graphics device.
#include "../src/range/road_network.hpp"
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

int main() try {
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
