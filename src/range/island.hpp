// koivu.hpp uses this file to read the world survey and sample its terrain features.
// It uses session_assets.hpp to hold the selected visual resources and starting object data.
#pragma once
#include "session_assets.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <future>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace top::range::island {
constexpr int edge=256, extent=16384;
struct Axis {
    std::int64_t cell;
    double local;
    static Axis split(double m) {
        if(!std::isfinite(m) || m < -extent || m >= extent) throw std::out_of_range("Island position");
        auto c=std::int64_t(std::floor(m/edge));
        return {c,m-c*edge};
    }
};
struct Point { int x{},z{}; };
struct Site { Point p; std::string type; };
struct Line { Point a,b; bool river; };
struct Lake { Point centre,radius; };
struct Plan {
    Point origin{};
    std::map<std::string,Site> sites;
    std::vector<Line> links;
    std::vector<Lake> lakes;
    Plan() {
        std::ifstream in(resources.survey);
        if(!in) in.open("../"+resources.survey);
        std::string line;
        if(!std::getline(in,line) || line!="Meridia 1") throw std::runtime_error("Missing or incompatible Meridia map");
        bool focus=false;
        while(std::getline(in,line)) {
            std::istringstream row(line);
            std::string type,name;
            if(!(row>>type) || type[0]=='#') continue;
            auto point=[&]{
                Point p;
                if(!(row>>p.x>>p.z)) throw std::runtime_error("Bad map point: "+line);
                Axis::split(p.x); Axis::split(p.z);
                return p;
            };
            if(type=="focus") {
                origin=point();
                if(focus || origin.x%edge || origin.z%edge) throw std::runtime_error("Invalid sector origin");
                focus=true;
            } else if(type=="road" || type=="river") {
                auto next=[&]() {
                    if(type=="river") return point();
                    if(!(row>>name)) throw std::runtime_error("Missing junction");
                    return sites.at(name).p;
                };
                auto a=next();
                do {
                    auto b=next();
                    links.push_back({a,b,type=="river"});
                    a=b;
                } while(row>>std::ws && !row.eof());
            } else if(type=="lake") {
                Lake l{point(),point()};
                if(l.radius.x<=0 || l.radius.z<=0) throw std::runtime_error("Invalid lake");
                lakes.push_back(l);
            } else {
                if((type!="city" && type!="town" && type!="port" && type!="airfield") ||
                    !(row>>name) || !sites.emplace(name,Site{point(),type}).second)
                    throw std::runtime_error("Invalid map site: "+line);
            }
            if(row>>name) throw std::runtime_error("Extra map data: "+line);
        }
        if(!focus) throw std::runtime_error("Missing map origin");
    }
};
enum class Biome { ocean, tundra, fjord, boreal, heath, alpine, farmland, steppe,
                   mediterranean, rainforest, savannah, desert, dunes, beach };
struct Sample { float metres; Biome biome; };
inline float saturate01(float t) {return std::clamp(t,0.f,1.f);}
inline Sample sample(float x,float z) {
    float a=std::atan2(z,x);
    float coast=13053+820*std::sin(5*a)+540*std::cos(9*a)+360*std::sin(17*a)+180*std::cos(41*a);
    float radial=std::hypot(x,z);
    coast+=118*std::sin(a*89)+64*std::sin(a*157)+38*std::cos(a*327);
    if(x<-3200 && z<-3400) coast-=1500*std::pow(std::max(0.f,std::cos(28*a)),6.f);
    float inland=coast-radial;
    if(radial>13000) {
        constexpr Point outliers[]={{-14300,-5500},{-10900,-10900},{-12300,-8850},
            {-3900,-14700},{9300,-11700},{14600,2800},{14200,3650},
            {11100,10300},{-7500,12800},{-8600,13100}};
        for(auto p:outliers) {
            float u=x-p.x,v=z-p.z;
            if(std::abs(u)>1300 || std::abs(v)>1300) continue;
            float r=470+135*std::sin(.013f*v+.004f*u)+70*std::cos(.017f*u);
            inland=std::max(inland,r-std::hypot(.92f*u+.33f*v,1.43f*v));
        }
    }
    if(inland<=0) return {std::max(-540.f,inland*.14f),Biome::ocean};
    float ridge=x-950*std::sin(z*.00081f);
    float h=saturate01(inland/1650)*(90+32*std::sin(x*.002f)*std::cos(z*.0016f)
        +1760*std::exp(-ridge*ridge/4600000-z*z/23500000));
    float band=z+590*std::sin(x*.0011f)+190*std::cos(x*.0032f)+110*std::sin(z*.006f);
    x+=850*std::sin(z*.00084f)+245*std::sin(z*.0041f)+95*std::cos(x*.006f);
    auto b=h>760 ? Biome::alpine : inland<100 ? Biome::beach :
        band<-11600 ? Biome::tundra : band<-6900 ? (x<-5300 ? Biome::fjord : Biome::boreal) :
        band<-3400 && x<0 ? Biome::heath : band<3200 ? (x<0 ? Biome::farmland :
        x<6000 ? Biome::steppe : Biome::mediterranean) : x<-2600 ? Biome::rainforest :
        x<2800 ? Biome::savannah : band<7900 ? Biome::desert : Biome::dunes;
    return {h,b};
}
// Feature profiles are sampled from the authored centre lines, independently
// of tile resolution. A crossing retains both route and water information.
struct Ground {
    Sample land;
    float roadDistance=1e6f,waterDistance=1e6f;
    bool submerged() const {return land.biome==Biome::ocean || waterDistance<0;}
};
inline Ground survey(const Plan& plan,float x,float z) {
    Ground g{sample(x,z)};
    if(g.land.biome==Biome::ocean) return g;
    for(auto [a,b,river]:plan.links) {
        float u=x-a.x,v=z-a.z,dx=float(b.x-a.x),dz=float(b.z-a.z);
        float t=saturate01((u*dx+v*dz)/std::max(1.f,dx*dx+dz*dz));
        float d=std::hypot(u-t*dx,v-t*dz);
        if(river) g.waterDistance=std::min(g.waterDistance,d-14);
        else g.roadDistance=std::min(g.roadDistance,d);
    }
    for(auto [c,r]:plan.lakes) {
        float t=std::hypot((x-c.x)/r.x,(z-c.z)/r.z);
        g.waterDistance=std::min(g.waterDistance,(t-1)*std::min(r.x,r.z));
    }
    g.land.metres-=3*saturate01((7-g.waterDistance)/12);
    if(!g.submerged()) {
        float ditch=std::max(0.f,1-std::abs(g.roadDistance-6)*.65f);
        g.land.metres+=.20f*saturate01((5-g.roadDistance)/2)-.32f*ditch;
    }
    return g;
}
// One authoritative height grid per cell. Coarser consumers subsample the
// same lattice. Edge samples are evaluated in integer map coordinates.
struct Tile {
    static constexpr int side=edge/2+1;
    std::array<float,side*side> h;
    float at(int x,int z) const {
        if(x<0 || z<0 || x>edge || z>edge || x%2 || z%2) throw std::out_of_range("Not a tile node");
        return h.at(z/2*side+x/2);
    }
};
using Key=std::pair<int,int>;
class Stream {
    using Page=std::shared_ptr<const Tile>;
    std::map<Key,std::shared_future<Page>> jobs;
public:
    template<class Height>
    void request(Key k,Height height) {
        if(jobs.contains(k)) return;
        if(k.first < -64 || k.first>=64 || k.second < -64 || k.second>=64)
            throw std::out_of_range("Invalid terrain cell");
        jobs.emplace(k,std::async(std::launch::async,[k,height]()->Page{
            auto tile=std::make_shared<Tile>();
            for(int j=0;j<Tile::side;++j) for(int i=0;i<Tile::side;++i)
                tile->h[j*Tile::side+i]=height(k.first*edge+i*2,k.second*edge+j*2);
            return tile;
        }));
    }
    Page read(Key k,bool wait=false) const {
        auto& job=jobs.at(k);
        if(!wait && job.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return {};
        return job.get();
    }
    void release(Key k){jobs.erase(k);}
};
}
