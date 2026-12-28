// Survey regression for public map builds. Exercise the same World 2 reader
// and water interpolation as terrain pages, independent of GPU and missions.
#include "../src/range/island.hpp"
#include <iostream>
int main(int argc,char** argv) {
    top::range::SoilMap soil;
    soil.side=3;
    soil.half=1;
    std::istringstream low("0 0 1 1950"),high("1 0 2 64250");
    soil.lake(low);
    soil.lake(high);
    if(soil.level(-1,-1)!=19.5f || soil.level(0,-1)!=642.5f) return 1;
    for(int i=1;i<argc;i++) {
        top::range::island::Plan map(argv[i]);
        auto peak=*std::max_element(map.grid.begin(),map.grid.end());
        std::cout<<map.gridSide<<" nodes per side, peak "<<peak<<" m, centre water "
                 <<map.ground.level(0,0)<<" m\n";
        if(map.gridSide!=map.ground.side) return 2;
    }
}
