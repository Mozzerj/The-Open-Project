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
#include <thread>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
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
        if(!std::isfinite(m) || m < -0x1p71 || m >= 0x1p71) throw std::out_of_range("Island position");
        auto c=std::int64_t(std::floor(m/edge));
        return {c,m-c*edge};
    }
};
// Subtract before narrowing to device coordinates. Unsigned subtraction
// also handles adjacent cells on opposite sides of zero without signed overflow.
inline float relative(Axis value,Axis eye) {
    bool negative=value.cell<eye.cell;
    auto span=negative ? std::uint64_t(eye.cell)-std::uint64_t(value.cell)
                       : std::uint64_t(value.cell)-std::uint64_t(eye.cell);
    if(span>0xffffff) throw std::out_of_range("Relative render window");
    return float((negative ? -double(span):double(span))*edge+(value.local-eye.local));
}
struct Point { int x{},z{}; };
struct Site { Point p; std::string type; };
struct Line { Point a,b; bool river; };
struct Lake { Point centre,radius; };
// A content revision for caches and LAN compatibility. Normalise CRLF
// so the same authored text works across Windows and Linux.
inline std::uint64_t revisionOf(std::istream& in) {
    std::uint64_t revision=14695981039346656037ull;
    for(char c;in.get(c);) if(c!='\r') revision=(revision^static_cast<unsigned char>(c))*1099511628211ull;
    return revision;
}
struct Plan {
    std::uint64_t revision{};
    Point origin{};
    std::map<std::string,Site> sites;
    std::vector<Line> links;
    std::vector<Lake> lakes;
    int half=extent,gridSide{};
    float coastRadius=13053,peak=1760;
    std::vector<Point> outliers;
    bool forestry=true;
    std::vector<float> grid;
    explicit Plan(const std::string& file=resources.survey) {
        std::ifstream in(file);
        if(!in) in.open("../"+file);
        if(!in) throw std::runtime_error("Missing survey "+file);
        revision=revisionOf(in);
        in.clear();
        in.seekg(0);
        std::string line;
        std::getline(in,line);
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(!in || (line!="World 2" && line!="Meridia 1")) throw std::runtime_error("Missing or incompatible world survey");
        bool focus=false,legacy=line=="Meridia 1",sized=legacy;
        if(legacy) outliers={{-14300,-5500},{-10900,-10900},{-12300,-8850},
            {-3900,-14700},{9300,-11700},{14600,2800},{14200,3650},
            {11100,10300},{-7500,12800},{-8600,13100}};

        while(std::getline(in,line)) {
            std::istringstream row(line);
            std::string type,name;
            if(!(row>>type) || type[0]=='#') continue;
            if(type=="half_extent") {
                if(sized || !(row>>half) || half<1024 || half>131072 || (half&(half-1)) || row>>name)
                    throw std::runtime_error("Invalid world half extent");
                sized=true;
                continue;
            }
            if(!sized) throw std::runtime_error("Expected half_extent first");
            if(type=="sector") {
                if(!(row>>name) || (name!="forestry" && name!="plain"))
                    throw std::runtime_error("Unknown detail sector");
                forestry=name=="forestry";
                if(row>>name) throw std::runtime_error("Extra sector data");
                continue;
            }
            if(type=="height_grid") {
                if(gridSide || !(row>>gridSide) || gridSide<2 || gridSide>2049 || row>>name)
                    throw std::runtime_error("Invalid height grid size");
                grid.resize(gridSide*gridSide);
                for(auto& h:grid) if(!(in>>h) || !std::isfinite(h) || std::abs(h)>10000)
                    throw std::runtime_error("Invalid height grid value");
                std::getline(in,line);
                if(line.find_first_not_of(" \t\r")!=std::string::npos) throw std::runtime_error("Extra heights");
                continue;
            }
            auto point=[&]{
                Point p;
                if(!(row>>p.x>>p.z)) throw std::runtime_error("Bad map point: "+line);
                if(p.x < -half || p.x>=half || p.z < -half || p.z>=half)
                    throw std::runtime_error("Point outside map");
                return p;
            };
            if(type=="relief") {
                if(!(row>>coastRadius>>peak) || !(coastRadius>0 && coastRadius<=half && peak>=0 && peak<=9000))
                    throw std::runtime_error("Invalid coastline or relief");
            } else if(type=="islet") {
                if(outliers.size()>=256) throw std::runtime_error("Too many islets");
                outliers.push_back(point());
            } else if(type=="focus") {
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
        if(!focus || std::max(std::abs(origin.x),std::abs(origin.z))>half-512) throw std::runtime_error("Missing map origin");
    }
};
enum class Biome { ocean, tundra, fjord, boreal, heath, alpine, farmland, steppe,
                   mediterranean, rainforest, savannah, desert, dunes, beach };
struct Sample { float metres; Biome biome; };
inline float saturate01(float t) {return std::clamp(t,0.f,1.f);}
inline Sample sample(const Plan& plan,float x,float z) {
    float a=std::atan2(z,x);
    float coast=plan.coastRadius+820*std::sin(5*a)+540*std::cos(9*a)+360*std::sin(17*a)+180*std::cos(41*a);
    float radial=std::hypot(x,z);
    coast+=118*std::sin(a*89)+64*std::sin(a*157)+38*std::cos(a*327);
    if(x<-3200 && z<-3400) coast-=1500*std::pow(std::max(0.f,std::cos(28*a)),6.f);
    float inland=coast-radial;
    if(radial>plan.coastRadius-53) {
        for(auto p:plan.outliers) {
            float u=x-p.x,v=z-p.z;
            if(std::abs(u)>1300 || std::abs(v)>1300) continue;
            float r=470+135*std::sin(.013f*v+.004f*u)+70*std::cos(.017f*u);
            inland=std::max(inland,r-std::hypot(.92f*u+.33f*v,1.43f*v));
        }
    }
    if(inland<=0) return {std::max(-540.f,inland*.14f),Biome::ocean};
    float ridge=x-950*std::sin(z*.00081f);
    float h=saturate01(inland/1650)*(90+32*std::sin(x*.002f)*std::cos(z*.0016f)
        +plan.peak*std::exp(-ridge*ridge/4600000-z*z/23500000));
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
    Ground g{};
    if(plan.gridSide) {
        int n=plan.gridSide;
        auto index=[&](float a){return std::clamp((a+plan.half)*(n-1)/(2.f*plan.half),0.f,float(n-1));};
        float u=index(x),v=index(z);
        int i=std::min(int(u),n-2),j=std::min(int(v),n-2);
        auto row=[&](int k){return std::lerp(plan.grid[k*n+i],plan.grid[k*n+i+1],u-i);};
        float h=std::lerp(row(j),row(j+1),v-j);
        g.land={h,h<=0 ? Biome::ocean : Biome::boreal};
    } else g.land=sample(plan,x,z);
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
// Workers never touch the simulation or a graphics device. Pending requests
// can be dropped at shutdown, but running jobs finish before their inputs die.
class Workers {
    std::mutex lock;
    std::condition_variable wake;
    std::deque<std::function<void()>> queue;
    bool done=false;
    std::vector<std::thread> threads;
public:
    Workers() {
        try {
            for(int i=0;i<2;++i) threads.emplace_back([this]{
                for(;;) {
                    std::unique_lock guard(lock);
                    wake.wait(guard,[&]{return done || !queue.empty();});
                    if(done) return;
                    auto task=std::move(queue.front());
                    queue.pop_front();
                    guard.unlock();
                    task();
                }
            });
        } catch(...) { stop(); throw; }
    }
    template<class F> auto submit(F fn) {
        auto task=std::make_shared<std::packaged_task<decltype(fn())()>>(std::move(fn));
        auto result=task->get_future().share();
        std::lock_guard guard(lock);
        queue.emplace_back([task]{(*task)();});
        wake.notify_one();
        return result;
    }
    ~Workers() {stop();}
private:
    void stop() {
        { std::lock_guard guard(lock); done=true; }
        wake.notify_all();
        for(auto& t:threads) t.join();
    }
};
class Stream {
    using Page=std::shared_ptr<const Tile>;
    std::map<Key,std::shared_future<Page>> jobs;
    int cells;
    Workers workers;
public:
    explicit Stream(int half=extent):cells(half/edge) {}
    template<class Height>
    void request(Key k,Height height) {
        if(jobs.contains(k)) return;
        if(k.first < -cells || k.first>=cells || k.second < -cells || k.second>=cells)
            throw std::out_of_range("Invalid terrain cell");
        jobs.emplace(k,workers.submit([k,height]()->Page{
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
