// The island test option checks streaming work and memory here.
// It requests survey regions through the same cell APIs used by the world.
// Offline cold traversal of the whole survey, independent of camera and Jolt.
#include "../src/range/meridia.hpp"
#include <iostream>
using namespace top::range::island;
int main() {
    Meridia map;
    auto p=map.plan.origin;
    for(int u=-512;u<=512;u+=2)
        if(std::abs(map.elevation(p.x+u,p.z)-map.roadLevel-top::range::koivu::node(u,0))>.00002f)
            throw std::runtime_error("Sector datum mismatch");
    // Replay identical paths at 10 Hz. The three speeds exercise camera demand,
    // independent of the vehicle solver and of host frame time.
    for(double speed:{1.5,15.,250.}) {
        int crossings=0;
        double checksum=0;
        for(int i=0;i<=1200;++i) {
            double x=(i-600)*speed*.1;
            if(i && std::floor(x/edge)!=std::floor((x-speed*.1)/edge)) ++crossings;
            checksum+=map.elevation(int(x),p.z);
        }
        std::cout<<"route_mps="<<speed<<" crossings="<<crossings<<" height_sum="<<checksum<<'\n';
    }
    Stream stream;
    int edges=0,late=0;
    auto start=std::chrono::steady_clock::now();
    auto height=[&](int x,int z){return map.elevation(x,z);};
    for(int direction:{1,-1}) {
        int row=direction>0 ? map.plan.origin.z/edge : 0;
        auto key=[&](int i){return Key{direction>0 ? i-64 : 63-i,row};};
        for(int i=0;i<128;++i) {
            // Two cells of look-ahead. Keep the last page until checking its join.
            for(int j=i;j<=i+2 && j<128;++j) stream.request(key(j),height);
            if(!stream.read(key(i))) ++late;
            auto page=stream.read(key(i),true);
            if(i>0) {
                auto prev=stream.read(key(i-1));
                if(!prev) throw std::runtime_error("Missing retained terrain");
                for(int z=0;z<=256;z+=2) {
                    if(prev->at(direction>0 ? 256 : 0,z)!=page->at(direction>0 ? 0 : 256,z))
                        throw std::runtime_error("Map seam");
                    ++edges;
                }
                stream.release(key(i-1));
            }
            for(int x=0;x<256;x+=2)
                if(page->at(x,40)!=height(key(i).first*256+x,row*edge+40))
                    throw std::runtime_error("Streamed height differs from source");
        }
        stream.release(key(127));
    }
    auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    std::cout<<"PASS survey cells=256 edge_samples="<<edges<<" pending_at_first_poll="<<late
             <<" seconds="<<elapsed<<" peak_height_bytes="<<4*sizeof(Tile)<<'\n';
}
