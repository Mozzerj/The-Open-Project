// M07 regression and measurement. Compare a batched thaw to chronological
// per-sample loss, then time the original frozen regional workload.
#include "../../src/range/soil.hpp"
#include <iostream>
using namespace top::range;

static void thaw(SoilArea area,WeatherLayout climate) {
    climate.mean=15;
    climate.daily=climate.annual=0;
    area.climate=std::make_shared<WeatherLayout>(climate);
    for(int tick:{17,100,1200}) {
        Soil s;
        s.start(area);
        for(float x:{-.1f,0.f}) {
            auto [k,i]=s.address({x,0,0});
            s.record(k,i,{0,0,0,x<0?-90:90});
        }
        if(s.prints.size()!=2) throw std::runtime_error("Missing seam cells");
        auto eager=s.weather;
        int marks[]={-90,90};
        while(eager.step<int(climate.clock.elapsed(tick)*Weather::perHour)) {
            auto before=eager.cells;
            eager.advance();
            for(int j=0;j<2;++j) {
                int cell=climate.index(j?0.f:-.1f,0);
                auto snow=eager.cells[cell].snow;
                int loss=int(std::round(std::abs(snow-before[cell].snow)*climate.snowRatio));
                int left=snow<.01f?0:std::max(0,std::abs(marks[j])-loss);
                marks[j]=j?left:-left;
            }
        }
        s.advanceWeather(tick);
        if(s.weather!=eager || s.sample({-.1f,0,0}).snow!=marks[0] ||
           s.sample({0,0,0}).snow!=marks[1] || (tick==1200 && (!s.prints.empty() || !s.tiles.empty())))
            throw std::runtime_error("Batched thaw diverged");
    }
}

int main() {
    SoilMap map;
    map.half=4096;
    map.side=2;
    map.cells.resize(4);
    map.habitats.resize(4);
    auto climate=std::make_shared<WeatherLayout>();
    climate->clock={2026,1,1,0,1};
    climate->initialSnow=100;
    climate->mean=-15;
    climate->build(4096,0,0,[](float,float){return 0.f;},[](float,float){return std::pair{0.f,1.f};});
    SoilArea area;
    area.map=&map;
    area.climate=climate;
    thaw(area,*climate);
    auto now=std::chrono::steady_clock::now;
    auto ms=[](auto d){return std::chrono::duration<double,std::milli>(d).count();};
    for(int count:{0,10000,100000,500000}) {
        Soil s;
        s.start(area);
        for(int i=0;i<count;++i) s.record(i/80,i%80+80,{5,50,50,10});
        s.publish();
        for(int pass=0;pass<7;++pass) {
            Soil next;
            next.start(area);
            auto start=now();
            auto bytes=s.save();
            auto snap=now();
            if(!next.restore(bytes) || !(next==s)) return 2;
            auto rest=now();
            next.advanceWeather(17);
            auto end=now();
            std::cout<<count<<" "<<bytes.size()<<" "<<ms(snap-start)<<" "<<ms(rest-snap)
                     <<" "<<ms(end-rest)<<" "<<next.weather.step<<" "<<next.prints.size()<<std::endl;
        }
    }
}
