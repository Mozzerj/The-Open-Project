// Mission environments define a calendar and moving fronts. Soil advances
// the water budget on the fixed mission clock. The renderer reads it without
// owning cells. SoilMap supplies the common physical material vocabulary.
#pragma once
#include "soil_map.hpp"
#include "bindings.hpp"
#include <chrono>
#include <bit>
#include <span>
#include <memory>
#include <numbers>

namespace top::range {
struct Calendar {
    int year{},month{},day{};
    float hour{},rate{};
    std::chrono::year_month_day start() const {
        using namespace std::chrono;
        return {std::chrono::year{year},std::chrono::month(unsigned(month)),std::chrono::day(unsigned(day))};
    }
    double elapsed(std::int64_t tick) const {return double(tick)*.01*rate;}
    std::chrono::year_month_day date(double hours) const {
        return std::chrono::sys_days{start()}+std::chrono::days{int(std::floor((hours+hour)/24))};
    }
    double season(double hours,int peakDay) const {
        using namespace std::chrono;
        auto d=date(hours);
        auto n=(sys_days{d}-sys_days{d.year()/January/1}).count()+1;
        return std::cos(2*std::numbers::pi*(n-peakDay+std::fmod(hours+hour,24.)/24)/(365+d.year().is_leap()));
    }
};
struct Front {
    float x{},z{},dx{},dz{},radius{},precip{},cooling{},period{},start{};
};
struct Climate {
    Calendar clock;
    float latitude{},longitude{},moonGain=1;
    int side=16,peakDay=205;
    float mean=5,annual=13,daily=3,lapse=.0065f,gradient{},breezeX{},breezeZ{};
    float interception=1,capacity=60,infiltration=6,drain=.6f,evaporation=.15f,pool=12;
    float snowRatio=10,melt=.18f,freeze=.25f,drift=.005f,initialSnow{},initialWater{},initialMoisture=.4f;
    float solarMelt{}; // Optional water equivalent per clear midday hour
    float rainSoftening=0; // opt-in loss of bearing capacity in churned wet soil
    float rutFill=0; // fraction of local depression available for retained water
    float freezingPoint{},daySwing=4,packPressure=65;
    SurfaceType thaw=SurfaceType::grass;
    std::array<float,12> canopy{},permeability{};
    std::vector<Front> fronts;
    std::uint64_t revision{};
};
struct Air {
    float temperature{},precip{},cloud{},windX{},windZ{};
};
struct WeatherLayout : Climate {
    struct Region {float x,z,height,canopy,permeability,spill; int outlet;};
    std::vector<Region> regions;
    float half{},originX{},originZ{};
    int index(float x,float z) const {
        auto axis=[&](float v){return int(std::clamp((v/half+1)*.5f*side,0.f,float(side-1)));};
        return axis(z+originZ)*side+axis(x+originX);
    }
    template<class Height,class Cover>
    void build(float extent,float ox,float oz,Height height,Cover cover) {
        half=extent; originX=ox; originZ=oz;
        regions.clear();
        for(int j=0;j<side;++j) for(int i=0;i<side;++i) {
            float x=half*((2*i+1.f)/side-1),z=half*((2*j+1.f)/side-1);
            auto [canopy,permeability]=cover(x-ox,z-oz);
            regions.push_back({x,z,height(x-ox,z-oz),canopy,permeability,pool,-1});
        }
        for(int i=0;i<side*side;++i) {
            auto& r=regions[i];
            float low=1e8f;
            for(int k:{i-side,i+side,i-1,i+1}) {
                if(k<0 || k>=side*side || std::abs(k%side-i%side)>1) continue;
                if(regions[k].height<low) {
                    low=regions[k].height;
                    if(low<r.height) r.outlet=k;
                }
            }
            // The shallow model caps basin storage. Unrouted overflow leaves
            // the model as outflow instead of becoming unbounded deep water.
            r.spill+=std::clamp((low-r.height)*1000,0.f,200.f);
        }
    }
    // Optics and lighting need the wind and cloud at a point between cells.
    // Physical cells add their own baseline temperature below.
    Air frontAt(float x,float z,double hours,float temperature=0) const {
        Air air{temperature,0,0,breezeX,breezeZ};
        for(auto& f:fronts) {
            if(hours<f.start) continue;
            double t=hours-f.start;
            if(f.period>0) t=std::fmod(t,f.period);
            float dx=float(x-f.x-f.dx*t*3600),dz=float(z-f.z-f.dz*t*3600);
            float w=std::max(0.f,1-(dx*dx+dz*dz)/(f.radius*f.radius));
            w*=w;
            air.cloud=std::max(air.cloud,w);
            air.precip+=f.precip*w;
            air.temperature-=f.cooling*w;
            air.windX+=f.dx*w;
            air.windZ+=f.dz*w;
        }
        return air;
    }
    Air sample(const Region& r,double hours,float annualPhase,float diurnal) const {
        return frontAt(r.x,r.z,hours,mean+annual*annualPhase+daily*diurnal-lapse*r.height+gradient*r.z/half);
    }
    Air observer(Vec eye,std::int64_t ticks) const {
        return frontAt(eye.x+originX,eye.z+originZ,clock.elapsed(ticks));
    }
    float diurnal(double hours) const {
        return float(std::cos((std::fmod(clock.hour+hours,24.)-15)*std::numbers::pi/12));
    }
};
struct Water {
    // Millimetres of water equivalent, including snow and surface ice.
    float canopy{},soil{},pond{},snow{},ice{},frost{};
    bool operator==(const Water&) const=default;
    float total() const {return canopy+soil+pond+snow+ice;}
    // Sub-cell water-equivalent depth (mm) for contacts. The regional
    // reservoir and sparse bed are persisted already. Never create water
    // from saturated soil or debit the reservoir on a read.
    struct Film { float liquid, frozen; };
    Film film(float depression,float drain,float fill) const {
        float supply=pond+ice;
        if(supply<=0) return {};
        float gain=std::max(0.f,1-drain);
        float held=std::max(0.f,depression)*fill*std::min(1.f,supply*gain/4);
        float scale=gain+held/supply;
        return {pond*scale,ice*scale};
    }
};
struct Weather {
    std::shared_ptr<const WeatherLayout> layout{};
    std::vector<Water> cells;
    std::int64_t step{};
    static constexpr int perHour=6;
    bool operator==(const Weather&) const=default;
    void begin(std::shared_ptr<const WeatherLayout> data) {
        layout=std::move(data);
        step=0;
        cells.clear();
        if(layout) cells.assign(layout->regions.size(),Water{0,layout->capacity*layout->initialMoisture,
            layout->initialWater,layout->initialSnow/layout->snowRatio});
    }
    Air air(float x,float z) const {
        auto& m=*layout;
        double t=double(step)/perHour;
        return m.sample(m.regions[m.index(x,z)],t,float(m.clock.season(t,m.peakDay)),m.diurnal(t));
    }
    const Water& at(float x,float z) const {return cells[layout->index(x,z)];}
    // One checked representation for save checkpoints and the reliable LAN baseline.
    size_t wordCount() const {return 4+cells.size()*6;}
    std::vector<std::uint32_t> snapshot() const {
        std::vector<std::uint32_t> words{unsigned(layout->revision),unsigned(layout->revision>>32),
            unsigned(step),unsigned(step>>32)};
        words.reserve(wordCount());
        for(auto& w:cells) for(float x:{w.canopy,w.soil,w.pond,w.snow,w.ice,w.frost})
            words.push_back(std::bit_cast<unsigned>(x));
        return words;
    }
    bool restore(std::span<const std::uint32_t> words) {
        if(!layout || words.size()!=wordCount() || words[0]!=unsigned(layout->revision) ||
           words[1]!=unsigned(layout->revision>>32) || words[3]>0x7fffffff) return false;
        auto next=cells;
        size_t i=4;
        for(auto& w:next) {
            for(auto p:{&w.canopy,&w.soil,&w.pond,&w.snow,&w.ice,&w.frost}) {
                *p=std::bit_cast<float>(words[i++]);
                if(!(*p>=0 && *p<=1e8f)) return false;
            }
            if(w.frost>1 || w.soil>layout->capacity+.001f) return false;
        }
        cells.swap(next);
        step=std::int64_t(words[3])<<32 | words[2];
        return true;
    }
    struct Budget {double input{},output{};};
    Budget advance() {
        auto& m=*layout;
        constexpr float dt=1.f/perHour;
        double t=(step+.5)/perHour;
        float phase=float(m.clock.season(t,m.peakDay)),day=m.diurnal(t);
        float solar=0;
        if(m.solarMelt>0) {
            float span=12+m.daySwing*phase;
            float noon=float(std::fmod(m.clock.hour+t,24.)-12);
            if(std::abs(noon)<span*.5f) solar=m.solarMelt*std::cos(noon*std::numbers::pi_v<float>/span);
        }
        auto partition=responseCurve(sim::snow);
        Budget budget;
        std::vector<float> runoff(cells.size()),drifts(cells.size());
        auto take=[](float& store,float demand) {
            float amount=std::clamp(demand,0.f,store);
            store-=amount;
            return amount;
        };
        for(int i=0;i<int(cells.size());++i) {
            auto& w=cells[i];
            auto& r=m.regions[i];
            auto a=m.sample(r,t,phase,day);
            float temp=a.temperature-m.freezingPoint;
            float fall=a.precip*dt;
            budget.input+=fall;
            float snow=fall*(partition?(*partition)(.5f+temp*.05f):std::clamp(.5f-.5f*temp,0.f,1.f));
            float rain=fall-snow;
            w.canopy+=take(rain,m.interception*r.canopy-w.canopy);
            float drying=m.evaporation*dt*(1-a.cloud)*std::clamp((temp+3)/15,0.f,2.f);
            float lost=take(w.canopy,drying);
            w.pond+=rain;
            float intake=m.infiltration*dt*r.permeability*(1-w.frost);
            w.soil+=take(w.pond,std::min(intake,m.capacity-w.soil));
            budget.output+=take(w.soil,m.drain*dt*(w.soil/m.capacity)*(1-w.frost));
            float surface=take(w.pond,drying-lost);
            budget.output+=lost+surface+take(w.soil,drying-lost-surface);
            w.snow+=snow;
            // Move only loose snow. Double buffering prevents a second move
            // in this step when a receiving cell has a larger index.
            int dx=0,dz=0;
            if(std::abs(a.windX)>std::abs(a.windZ)) dx=a.windX>0 ? 1 : -1;
            else dz=a.windZ>0 ? 1 : -1;
            int next=i+dx+dz*m.side;
            if(temp<0 && next>=0 && next<int(cells.size()) && std::abs(next%m.side-i%m.side)<=1)
                drifts[next]+=take(w.snow,w.snow*m.drift*dt*std::hypot(a.windX,a.windZ)*(1-r.canopy));
            if(temp<0) {
                w.ice+=take(w.pond,-temp*m.freeze*dt);
                w.frost=std::min(1.f,w.frost-temp*m.freeze*dt/(20+w.snow));
            } else {
                float energy=temp*m.melt*dt;
                float melt=take(w.snow,energy);
                w.pond+=melt+take(w.ice,energy-melt);
                w.frost=std::max(0.f,w.frost-energy/20);
            }
            if(solar>0 && w.snow>0)
                w.pond+=take(w.snow,solar*dt*(1-a.cloud)*saturate((temp+4)*.25f));
            float overflow=take(w.pond,w.pond-r.spill);
            if(r.outlet<0) budget.output+=overflow;
            else runoff[r.outlet]+=overflow;
        }
        for(size_t i=0;i<cells.size();++i) {
            cells[i].pond+=runoff[i];
            cells[i].snow+=drifts[i];
        }
        ++step;
        return budget;
    }
};
}
