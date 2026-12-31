// Exercise World 2 fixtures using the actual static mesh and collision paths.
// The sloped lattice and shifted origin expose bad height or coordinate frames.
#include "../src/range/landmark_mesh.hpp"
#include <iostream>
#include <sstream>

using namespace top::range;

int main() try {
    island::SiteDetails site;
    auto read=[&](const char* text) {
        std::istringstream row(text);
        std::string type;
        row>>type;
        site.read(type,row,1024);
    };
    auto require=[](bool valid,const char* message) {
        if(!valid) throw std::runtime_error(message);
    };
    read("marking 254 -256 260 -256 1 16777215");
    read("beacon 256 -250 .5 16776960");
    read("parking east 280 -240 -45 12");
    read("site_box 256 -256 12 8 10 0");
    for(auto text:{"marking 1 0 1 0 .5 1","marking 0 0 129 0 1 1","beacon 0 0 .5 16777216",
                   "beacon 0 0 -1 1","parking east 0 0 90 12","parking bad/id 1 0 0 1",
                   "parking bad 0 0 -361 1","site_box 0 0 47 4 1 1","site_box 1023 0 4 4 4 1",
                   "site_box 0 0 1 1 1 0 extra"}) {
        try {read(text);} catch(const std::runtime_error&) {continue;}
        throw std::runtime_error("Bad fixture accepted");
    }
    auto ground=[](float x,float z){return 10.f+.1f*x+.2f*z;};
    Landmarks solids;
    site.place({256,0,-256},solids,ground);
    auto& spot=site.parking.at("east");
    require(spot.centre==Vec{24,0,16} && spot.heading==-45 && spot.radius==12,"Parking metadata");
    int found=0;
    solids.nearby({},[&](Box b){
        ++found;
        require(b.lo.y<ground(-6,-4) && b.hi.y>=ground(6,4)+9.99f,"Foundation on a slope");
        require(boxEntry(b,{0,b.hi.y+5,0},{0,-1,0},10)==5,"Building roof ray");
    });
    require(found==1,"Only buildings should block traffic");
    MeshBuilder out;
    island::drawFixtures(site,ground,[&](float,float)->MeshBuilder& {return out;});
    int lamps=0,paint=0;
    for(auto& v:out.mesh) {
        Vec p=v.pos;
        if(v.material==15) {
            ++lamps;
            require(std::abs(p.y-ground(0,6)-.5f)<.081f && v.colour.z==0,"Lens on slope");
        } else if(v.colour==Vec{1,1,1}) {
            ++paint;
            require(std::abs(p.y-ground(p.x,p.z)-.035f)<.001f,"Marking floats above road");
        }
    }
    require(lamps==36 && paint==18,"Static mesh counts");
    site.beacons.resize(16381); // Together with one of each other kind.
    bool full=false;
    try {read("beacon 0 0 1 1");} catch(const std::runtime_error&) {full=true;}
    require(full,"Fixture budget must include all record types");
    std::cout<<"PASS survey fixtures\n";
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
