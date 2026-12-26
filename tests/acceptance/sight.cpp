// Compare serial, ordered hierarchy and bounded worker traversal for M06.
// Synthetic terrain rows keep triangle order stable. Batch includes join time.
#include "../../src/range/sight.hpp"
#include "../../src/batch.hpp"
#include <chrono>
#include <iostream>
using namespace top::range;
using Clock=std::chrono::steady_clock;
int main() {
    Sight direct;
    for(int z=-64;z<64;++z) for(int x=-64;x<64;++x) {
        Vec p{float(x),0,float(z)};
        direct.triangle(p,p+Vec{1,0,0},p+Vec{0,0,1},Surface::steel);
        direct.triangle(p+Vec{1,0,1},p+Vec{1,0,0},p+Vec{0,0,1},Surface::panel);
    }
    auto fast=direct;
    auto start=Clock::now();
    fast.seal();
    std::cout<<"build_us "<<std::chrono::duration<double,std::micro>(Clock::now()-start).count()
             <<" bytes "<<fast.indexBytes()<<'\n';
    top::Batch pool(4,4096);
    for(int count:{32,200,4096}) {
        using Result=std::pair<float,Surface>;
        std::vector<Result> data[3];
        std::vector<double> times[3];
        for(auto& v:data) v.resize(count);
        for(int k=0;k<41;++k) {
            for(int j=0;j<3;++j) {
                int mode=k%2?2-j:j;
                const Sight& geo=mode?fast:direct;
                auto trace=[&](size_t i) {
                    Vec eye{float(i%103)-50+.002f*k,1,float(i%89)-44};
                    Vec dir=i%3==0?Vec{0,-1,0}:i%3==1?Vec{0,0,1}:Vec{0,-.6f,.8f};
                    auto& out=data[mode][i];
                    out.first=geo.trace(eye,dir,i%3==0?2.15f:500,0,&out.second);
                    return true;
                };
                start=Clock::now();
                if(mode==2) {
                    if(!pool.run(count,trace).success) throw std::runtime_error("batch");
                } else for(int i=0;i<count;++i) trace(i);
                if(k) times[mode].push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
            }
            if(data[0]!=data[1] || data[0]!=data[2]) throw std::runtime_error("ordered contact mismatch");
        }
        for(auto& series:times) {
            std::sort(series.begin(),series.end());
            std::cout<<count<<" median/p95/max_us "<<series[19]<<" "<<series[37]<<" "<<series.back()<<'\n';
        }
    }
}
