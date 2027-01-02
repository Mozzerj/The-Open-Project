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
    if(soil.level(-1,-1)!=19.5f || soil.level(0,-1)!=642.5f || !soil.fetchRows.empty()) return 1;
    top::range::SoilMap lake;
    lake.side=5;
    lake.half=2;
    std::istringstream first("1 1 1 42100 fetch:\"#$%"), second("3 1 1 42100 fetch:````");
    lake.lake(first);
    lake.lake(second);
    if(lake.level(-1,-1)!=421.f || lake.lakeFetch(-1,-1)!=(1u|2u<<6|3u<<12|4u<<18) ||
       lake.lakeFetch(1,-1)!=0xffffff || lake.lakeFetch(0,-1) || lake.lakeFetch(-2,-1) ||
       lake.lakeFetch(2,-1) || lake.lakeFetch(-1,0)) return 3;
    for(auto bad:{"1 1 1 1 fetch:!!!!","1 2 1 1 fetch:!!!","1 2 1 1 fetch:!!!a",
                  "1 2 1 1 fetch:!!!! extra","1 2 1 1"}) {
        std::istringstream line(bad);
        auto copy=lake;
        try {copy.lake(line); return 4;} catch(const std::runtime_error&) {}
    }
    for(int i=1;i<argc;i++) {
        top::range::island::Plan map(argv[i]);
        auto peak=*std::max_element(map.grid.begin(),map.grid.end());
        std::cout<<map.gridSide<<" nodes per side, peak "<<peak<<" m, centre water "
                 <<map.ground.level(0,0)<<" m\n";
        if(map.gridSide!=map.ground.side) return 2;
    }
}
