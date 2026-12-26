// Crowds benchmark for M06. Compare exact moving door and vehicle-sized
// contacts with a sorted multi-cell trial before shipping any new index.
#include "../../src/range/physical_objects.hpp"
#include <chrono>
#include <iostream>
#include <tuple>
using namespace top::range;
using Clock=std::chrono::steady_clock;
using Entry=std::tuple<int,int,int>;
int main() {
    for(bool dense:{false,true}) for(int count:{32,200,1024}) {
        Objects bodies(count);
        std::vector<Entry> cells;
        std::vector<int> large,hits,expected,ids;
        double direct=0,indexed=0;
        size_t total=0;
        for(int frame=0;frame<20;++frame) {
            auto visit=[](const PhysicalObject& o,auto emit) {
                float r=o.half.x+o.half.z+.001f;
                auto cell=[](float x){return int(std::floor(x/4));};
                for(int x=cell(o.center.x-r);x<=cell(o.center.x+r);++x)
                    for(int z=cell(o.center.z-r);z<=cell(o.center.z+r);++z) emit(x,z);
            };
            for(int i=0;i<count;++i) {
                auto& o=bodies[i];
                o.flags=hinged;
                o.half=i==0?Vec{12,1,1}:i%7?Vec{.55f,1,.08f}:Vec{1.5f,1,3.5f};
                float gap=dense?.52f:3.7f;
                o.pivot={gap*(i%32-16)+frame*.27f,float(i%3)*1.1f,gap*(i/32-6)};
                o.rotate(.11f*frame+.03f*i);
            }
            for(int pass=0;pass<2;++pass) {
                bool grid=(pass+frame)%2;
                auto start=Clock::now();
                auto& out=grid?hits:expected;
                out.clear();
                if(grid) {
                    cells.clear(); large.clear();
                    for(int i=0;i<count;++i) {
                        if(bodies[i].half.x+bodies[i].half.z>8) large.push_back(i);
                        else visit(bodies[i],[&](int x,int z){cells.emplace_back(x,z,i);});
                    }
                    std::sort(cells.begin(),cells.end());
                }
                for(int i=0;i<count;++i) {
                    auto test=[&](int j){
                        if(j!=i && bodies[i].overlaps(bodies[j])) out.push_back(j);
                    };
                    if(grid) {
                        ids=large;
                        visit(bodies[i],[&](int x,int z){
                            auto it=std::lower_bound(cells.begin(),cells.end(),Entry{x,z,0});
                            for(;it!=cells.end() && std::get<0>(*it)==x && std::get<1>(*it)==z;++it)
                                ids.push_back(std::get<2>(*it));
                        });
                        std::sort(ids.begin(),ids.end());
                        ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
                        for(int j:ids) test(j);
                    } else for(int j=0;j<count;++j) test(j);
                    out.push_back(-1);
                }
                (grid?indexed:direct)+=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            }
            if(hits!=expected) throw std::runtime_error("contact order");
            total+=hits.size()-count;
        }
        std::cout<<dense<<" "<<count<<" "<<total<<" "<<direct/20<<" "<<indexed/20<<" "<<cells.capacity()*sizeof(Entry)<<"\n";
    }
}
