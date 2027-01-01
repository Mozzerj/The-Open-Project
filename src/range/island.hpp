// koivu.hpp uses this file to read the world survey and sample its terrain features.
// It uses session_assets.hpp to hold the selected visual resources and starting object data.
#pragma once
#include "../engine/core/worker_budget.hpp"
#include "session_assets.hpp"
#include "site_details.hpp"
#include "soil_map.hpp"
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
#include <limits>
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
inline std::uint64_t revisionOf(std::istream& in,bool binary=false) {
    std::uint64_t revision=14695981039346656037ull;
    // Hash packed surveys verbatim, including bytes equal to CR.
    std::array<char,16384> block;
    while(in) {
        in.read(block.data(),block.size());
        auto count=in.gcount();
        for(int i=0;i<count;++i) if(binary || block[i]!='\r')
            revision=(revision^static_cast<unsigned char>(block[i]))*1099511628211ull;
    }
    return revision;
}
struct Cover {
    int material=38, density{}, height{}, crown{};
    bool field{};
};
struct District {
    Point centre;
    int radius, spacing, floors;
    std::string style;
};
struct Flight {
    std::string name;
    Point from,to;
    int altitude,frames;
};
struct Plan {
    SoilMap ground;
    unsigned seed{};
    int roadWidth=10, riverWidth=28, stripLength=900;
    bool populated{};
    std::array<Cover,14> cover{};
    std::vector<District> districts;
    std::vector<Flight> flights;
    std::uint64_t revision{};
    Point origin{};
    std::map<std::string,Site> sites;
    std::vector<Line> links;
    std::vector<std::vector<float>> grades;
    void gradeRoads();
    std::vector<Lake> lakes;
    int half=extent,gridSide{};
    float coastRadius=13053,peak=1760;
    std::vector<Point> outliers;
    bool forestry=true;
    std::vector<float> grid;
    SiteDetails fixtures;
    explicit Plan(const std::filesystem::path& file=assets().survey) {
        std::ifstream in(file,std::ios::binary);
        if(!in && file.is_relative()) in.open(".."/file,std::ios::binary);
        if(!in) throw std::runtime_error("Missing survey "+file.filename().string());
        std::string line;
        std::getline(in,line);
        if(!line.empty() && line.back()=='\r') line.pop_back();
        bool binary=line=="World 2B";
        if(!in || (!binary && line!="World 2" && line!="Meridia 1")) throw std::runtime_error("Missing or incompatible world survey");
        auto body=in.tellg();
        in.seekg(0);
        revision=revisionOf(in,binary);
        in.clear();
        in.seekg(body);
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
            if(type=="cliff" || type=="escarpment") {
                if(ground.cliff || !ground.bedStyle) throw std::runtime_error("Expected one cliff after bed material");
                ground.cliff=std::make_shared<Cliff>(row,half,type=="escarpment");
                continue;
            }
            if(!binary && (type=="bed_pages" || type=="bed_strip"))
                throw std::runtime_error("Packed relief requires World 2B");
            if(type=="bed_pages") {ground.pages.read(row,in,half);continue;}
            if(type=="bed_region") {ground.readRegion(row,in);continue;}
            if(type=="bed_face" || type=="bed_strip") {
                RockField::require(!ground.region.empty());
                auto w=std::make_shared<Cliff>(row,half,true,true,type=="bed_strip" ? &in : nullptr);
                auto key=SoilMap::faceKey(w->x-origin.x,w->z-origin.z);
                if(!ground.faces.emplace(key,w).second) throw std::runtime_error("Overlapping fault pages");
                continue;
            }
            if(type=="bed_winter") {
                auto& s=ground.winter;
                if(!ground.bedStyle || s.y || !(row>>s.x>>s.y>>s.z) || row>>name ||
                   !(s.x>=0 && s.y>s.x && s.y<=.4f && s.z>=0 && s.z<=1))
                    throw std::runtime_error("Invalid snow depth limits");
                continue;
            }
            if(type=="bed_hold") {ground.snowTile(row,half);continue;}
            if(type=="bed_scan") {ground.bedScan(row,in);continue;}
            if(type=="bed_optics") {
                auto& s=ground.stone;
                auto& d=ground.ranges;
                if(ground.bedStyle<1.875f || d.x || !(row>>s.x>>s.y>>s.z>>d.x>>d.y>>d.z) || row>>name ||
                   !(s.x>=0 && s.x<=.08f && s.y>=0 && s.y<=1 && s.z>=2 && s.z<=256 &&
                     d.x>0 && d.x<d.y && d.y<d.z && d.z<=100))
                    throw std::runtime_error("Invalid rock relief or missing packed photo");
                continue;
            }
            if(type=="bed_detail") {ground.bedDetail(row,half);continue;}
            if(type=="bed_lod") {ground.bedLevel(row,half);continue;}
            if(type=="bed_pixels" || type=="bed_relief") {
                ground.bedPhoto(row);
                if(type=="bed_relief") ground.bedStyle+=1.f/16; // same atlas slot, packed slopes
                continue;
            }
            if(type=="bed_material" || type=="bed_tile") {
                ground.bedRecord(type=="bed_material",row,half);
                continue;
            }
            if(type=="rock_lod" || type=="rock_shape" || type=="rock_block" || type=="rock_skin") {
                if(type=="rock_lod") {
                    RockField::require(!ground.rocks);
                    ground.rocks=std::make_shared<RockField>();
                }
                RockField::require(bool(ground.rocks));
                ground.rocks->read(type,row,half);
                continue;
            }
            if(type=="erosion_tile") {ground.erosionTile(row,half);continue;}
            if(type=="route_section") {ground.routes.section(row,ground.columns); continue;}
            if(type=="snow_hold") {ground.retention(row);continue;}
            if(type=="route_margin") {ground.routes.margin(row); continue;}
            if(type=="route_wear") {ground.routes.wear(row); continue;}
            if(type=="route_span") {ground.routes.span(row,half); continue;}
            if(type=="marking" || type=="beacon" || type=="parking" || type=="site_box" ||
               type=="site_home" || type=="site_finish" || type=="site_fence" || type=="site_yard") {
                fixtures.read(type,row,half);
                continue;
            }
            if(type=="soil_column") {ground.column(row); continue;}
            if(type=="habitat_grid") {ground.regions(row,in); continue;}
            if(type=="environment_grid") {ground.climateGrid(row,in); continue;}
            if(type=="water_span") {ground.lake(row); continue;}
            if(type=="soil_grid") {ground.read(row,in); continue;}
            if(type=="height_grid") {
                if(gridSide || !(row>>gridSide) || gridSide<2 || gridSide>2049 || row>>name)
                    throw std::runtime_error("Invalid height grid size");
                grid.resize(gridSide*gridSide);
                for(auto& h:grid) if(!(in>>h) || !std::isfinite(h) || std::abs(h)>std::sqrt(std::numeric_limits<float>::max())/4)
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
            if(type=="landscape") {
                if(populated || !(row>>seed>>roadWidth>>riverWidth>>stripLength) ||
                   roadWidth<4 || roadWidth>40 || riverWidth<4 || riverWidth>256 ||
                   stripLength<200 || stripLength>4000)
                    throw std::runtime_error("Invalid landscape dimensions");
                populated=true;
            } else if(type=="cover") {
                int id;
                Cover c;
                if(!(row>>id>>c.material>>c.density>>c.height>>c.crown>>c.field) ||
                   id<0 || id>=14 || c.material<20 || c.material>31 ||
                   c.density<0 || c.density>100 || c.height<1 || c.height>40 ||
                   c.crown<0 || c.crown>2) throw std::runtime_error("Invalid regional cover");
                cover[id]=c;
            } else if(type=="district") {
                District d{};
                if(!(row>>name>>d.style>>d.radius>>d.spacing>>d.floors) ||
                   (d.style!="residential" && d.style!="industrial" && d.style!="base" &&
                    d.style!="port" && d.style!="airfield") || d.radius<40 || d.radius>1200 ||
                   d.spacing<28 || d.spacing>160 || d.floors<1 || d.floors>30 || districts.size()>=256)
                    throw std::runtime_error("Invalid district");
                d.centre=sites.at(name).p;
                districts.push_back(d);
            } else if(type=="flight") {
                Flight f;
                if(!(row>>f.name) || f.name.empty() || f.name.size()>32 ||
                   f.name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789")!=std::string::npos)
                    throw std::runtime_error("Invalid route label");
                f.from=point(); f.to=point();
                if(!(row>>f.altitude>>f.frames) || f.altitude<5 || f.altitude>5000 ||
                   f.frames<2 || f.frames>5000 || flights.size()>=32)
                    throw std::runtime_error("Invalid flight");
                flights.push_back(f);
            } else if(type=="relief") {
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
                if((type!="city" && type!="town" && type!="port" && type!="airfield" && type!="junction") ||
                    !(row>>name) || !sites.emplace(name,Site{point(),type}).second)
                    throw std::runtime_error("Invalid map site: "+line);
            }
            if(row>>name) throw std::runtime_error("Extra map data: "+line);
        }
        if(!focus || std::max(std::abs(origin.x),std::abs(origin.z))>half-512) throw std::runtime_error("Missing map origin");
        if(ground.pages.side && (forestry || ground.region.empty() || !ground.habitats.empty()))
            throw std::runtime_error("Relief pages require plain seasonal rock");
        // Habitat surveys can supply regional rock coverage without a binary relief atlas.
        if(ground.scanSize && (ground.pages.side || (!ground.region.empty() && !ground.habitats.empty())))
            ground.scanSnow.z=ground.stone.y;
        ground.pagedBed=!forestry && (ground.rocks || ground.bedStyle);
        ground.half=half;
        ground.originX=origin.x;
        ground.originZ=origin.z;
        ground.revision=revision;
        if(populated) gradeRoads();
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
    bool street{},strip{},deck{};
    bool submerged() const {return land.biome==Biome::ocean || waterDistance<0;}
};
// Terrain and reflection surveys share the baked road grades. Sample the
// spatial grid directly so distant water never scans every settlement link.
inline float gridHeight(const Plan& plan,float x,float z) {
    int n=plan.gridSide;
    auto index=[&](float a){return std::clamp((a+plan.half)*(n-1)/(2.f*plan.half),0.f,float(n-1));};
    float u=index(x),v=index(z);
    int i=std::min(int(u),n-2),j=std::min(int(v),n-2);
    auto row=[&](int k){return std::lerp(plan.grid[k*n+i],plan.grid[k*n+i+1],u-i);};
    float h=std::lerp(row(j),row(j+1),v-j);
    auto route=plan.ground.routes.at(x,z);
    return std::lerp(h,route.height,route.weight);
}
inline Ground survey(const Plan& plan,float x,float z) {
    Ground g{};
    if(plan.gridSide) {
        float h=gridHeight(plan,x,z);
        g.land={h,h<=0 ? Biome::ocean : Biome::boreal};
    } else g.land=sample(plan,x,z);
    if(g.land.biome==Biome::ocean) return g;
    float grade=g.land.metres;
    for(size_t k=0;k<plan.links.size();++k) {
        auto [a,b,river]=plan.links[k];
        float u=x-a.x,v=z-a.z,dx=float(b.x-a.x),dz=float(b.z-a.z);
        float t=saturate01((u*dx+v*dz)/std::max(1.f,dx*dx+dz*dz));
        float d=std::sqrt(length2(u-t*dx,v-t*dz));
        if(river) g.waterDistance=std::min(g.waterDistance,d-plan.riverWidth*.5f);
        else if(d<g.roadDistance) {
            g.roadDistance=d;
            if(!plan.grades.empty() && d<96) {
                auto& profile=plan.grades[k];
                float index=t*(profile.size()-1);
                size_t j=std::min(size_t(index),profile.size()-2);
                grade=std::lerp(profile[j],profile[j+1],index-j);
            }
        }
    }
    for(auto [c,r]:plan.lakes) {
        float t=std::hypot((x-c.x)/r.x,(z-c.z)/r.z);
        g.waterDistance=std::min(g.waterDistance,(t-1)*std::min(r.x,r.z));
    }
    if(plan.populated) {
        for(const auto& d:plan.districts) {
            float u=x-d.centre.x,v=z-d.centre.z;
            if(d.style=="airfield") {
                float outside=std::max(std::abs(u)-plan.stripLength*.5f,std::abs(v)-24);
                if(outside<180) {
                    float level=plan.gridSide ? g.land.metres : sample(plan,float(d.centre.x),float(d.centre.z)).metres;
                    g.land.metres=std::lerp(level,g.land.metres,saturate01(outside/180));
                    g.strip=outside<=0;
                }
            }
            if(std::max(std::abs(u),std::abs(v))<d.radius)
                g.street|=std::min(std::abs(std::remainder(u,float(d.spacing))),
                                   std::abs(std::remainder(v,float(d.spacing))))<3.5f;
        }
        if(!plan.grades.empty()) {
            float blend=saturate01((g.roadDistance-plan.roadWidth*.5f-2)/72);
            g.land.metres=std::lerp(grade,g.land.metres,blend*blend*(3-2*blend));
        }
        g.deck=g.waterDistance<7 && g.roadDistance<=plan.roadWidth*.5f+1;
        // Solid causeways keep the same deck height for wheels and walking.
        float bank=saturate01((g.roadDistance-plan.roadWidth*.5f-1)/5);
        g.land.metres-=3*saturate01((7-g.waterDistance)/12)*bank;
        if(!g.strip && !g.street && g.waterDistance>7)
            g.land.metres-=.23f*std::max(0.f,1-std::abs(g.roadDistance-plan.roadWidth*.5f-2)*.6f);
        return g;
    }
    g.land.metres-=3*saturate01((7-g.waterDistance)/12);
    if(!g.submerged()) {
        float ditch=std::max(0.f,1-std::abs(g.roadDistance-6)*.65f);
        g.land.metres+=.20f*saturate01((5-g.roadDistance)/2)-.32f*ditch;
    }
    return g;
}
// Build shared road elevations before any workers start. Constrain both
// directions to avoid a cliff on approach to a fixed junction. Keep the
// initial survey ungraded until every link has been evaluated.
inline void Plan::gradeRoads() {
    std::vector<std::vector<float>> profiles(links.size());
    for(size_t k=0;k<links.size();++k) {
        auto [a,b,river]=links[k];
        if(river) continue;
        float length=std::hypot(float(b.x-a.x),float(b.z-a.z));
        int steps=std::max(1,int(std::ceil(length/32)));
        auto& p=profiles[k];
        for(int j=0;j<=steps;++j) {
            float t=float(j)/steps;
            auto g=survey(*this,std::lerp(float(a.x),float(b.x),t),std::lerp(float(a.z),float(b.z),t));
            p.push_back(g.land.metres);
        }
        float rise=std::max(.14f*length,std::abs(p.back()-p.front()))/steps;
        for(int j=steps-1;j>0;--j) p[j]=std::clamp(p[j],p[j+1]-rise,p[j+1]+rise);
        for(int j=1;j<steps;++j) {
            float rem=(steps-j)*rise;
            p[j]=std::clamp(p[j],p[j-1]-rise,p[j-1]+rise);
            p[j]=std::clamp(p[j],p.back()-rem,p.back()+rem);
        }
    }
    grades=std::move(profiles);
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
    using Clock=std::chrono::steady_clock;
    struct Task {
        std::function<void()> run;
        size_t bytes;
        uint64_t ticket;
        Clock::time_point born;
    };
    std::deque<Task> queue;
    size_t queuedBytes{};
    static constexpr size_t byteBudget=2*1024*1024;
    bool done=false;
    WorkerBudget budget{2};
    std::vector<std::thread> threads;
public:
    Workers() {
        try {
            for(size_t i=0;i<budget.count();++i) threads.emplace_back([this]{
                for(;;) {
                    std::unique_lock guard(lock);
                    wake.wait(guard,[&]{return done || !queue.empty();});
                    if(done) return;
                    auto task=std::move(queue.front());
                    queuedBytes-=task.bytes;
                    queue.pop_front();
                    guard.unlock();
                    task.run();
                }
            });
        } catch(...) { stop(); throw; }
    }
    struct Load { size_t count,bytes; double oldestMs; };
    Load load() {
        std::lock_guard guard(lock);
        return {queue.size(),queuedBytes,queue.empty()?0.:
                std::chrono::duration<double,std::milli>(Clock::now()-queue.front().born).count()};
    }
    // Only pending visual refinement has a ticket. Running work retains its inputs.
    bool cancel(uint64_t ticket) {
        if(!ticket) return false;
        std::lock_guard guard(lock);
        for(auto it=queue.begin();it!=queue.end();++it) if(it->ticket==ticket) {
            queuedBytes-=it->bytes;
            queue.erase(it);
            return true;
        }
        return false;
    }
    template<class F> auto submit(F fn,uint64_t ticket=0) {
        // A queued job owns its inputs until completion, even after its submitter retires.
        auto task=std::make_shared<std::packaged_task<decltype(fn())()>>(
            [snapshot=installed,work=std::move(fn)]() mutable {
                BindingScope guard(snapshot);
                return work();
            });
        auto result=task->get_future().share();
        constexpr size_t bytes=sizeof(Task)+sizeof(F)+sizeof(Snapshot)+sizeof(decltype(fn()));
        std::unique_lock guard(lock);
        if(threads.empty()) {guard.unlock(); (*task)(); return result;}
        if(queue.size()>=32 || queuedBytes+bytes>byteBudget) {
            // Required loads apply backpressure to their producer. Refinements retry next view.
            guard.unlock();
            if(ticket) return decltype(result){};
            (*task)();
            return result;
        }
        queue.push_back({[task]{(*task)();},bytes,ticket,Clock::now()});
        queuedBytes+=bytes;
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
