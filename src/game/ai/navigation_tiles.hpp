// Shared map compiler and authority input. Store checked spans, never opaque
// Detour pointers. Cold cells outside the authored working set use the same sampler.
#pragma once
#include "navmesh.hpp"
#include "../../range/world.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
namespace top::range::nav {
constexpr int width=80;
inline float distance(Vec a,Vec b){return std::sqrt(length2(a.x-b.x,a.z-b.z));}
inline Vec ground(const World& w,Vec p){
    p.y=w.terrain.ground(p.x,p.z);
    return p;
}
inline int surface(const World& w,Vec v,const Profile& p,float& cost){
    if(!w.terrain.contains(v.x,v.z,p.radius))return -1;
    auto soil=w.terrain.soil;
    auto& area=soil?soil->area:w.soilArea;
    Soil::Layers layers;
    auto mat=soil && area.enabled()?soil->profile(v,0,nullptr,nullptr,&layers):
        materials()[int(layers.exposed=area.material(v.x,v.z))];
    int type=int(layers.snow>=60?SurfaceType::snow:layers.exposed);
    if(mat.depth>p.depth)return -1;
    auto rule=responseCurve(sim::travel);
    cost=p.costs[type]+(rule?(*rule)(mat.drag):mat.drag*p.drag);
    if(area.map && p.road!=1 && area.map->routes.at(v.x+area.map->originX,v.z+area.map->originZ).column>=0)
        cost*=p.road;
    return type;
}
inline bool openable(const PhysicalObject& o,const Profile& p){
    return p.doors && !p.vehicle && o.has(hinged) && !o.locked && !o.secured && (o.yaw<.08f || o.driving);
}
inline bool overlaps(const Box& b,Vec a,float r){
    if(a.x<b.lo.x-r || a.x>b.hi.x+r || a.z<b.lo.z-r || a.z>b.hi.z+r)return false;
    return length2(a.x-std::clamp(a.x,b.lo.x,b.hi.x),a.z-std::clamp(a.z,b.lo.z,b.hi.z))<r*r;
}
// The same headroom and radius checks apply on each storey.
inline bool fits(const World& w,Vec a,const Profile& p,float pad){
    bool blocked=false;
    auto box=[&](const Box& b){
        if(b.hi.y>a.y+.001f && b.lo.y<a.y+p.height && overlaps(b,a,p.radius+pad))blocked=true;
    };
    w.terrain.nearby(a,box,p.radius+pad);
    for(auto& b:w.solids)box(b);
    if(blocked)return false;
    for(auto& o:w.dynamic)if(!openable(o,p) && o.touches(a,p.height,p.radius+pad))return false;
    if(w.truck && w.truck->touches(a,p.height))return false;
    for(auto& truck:w.otherVehicles)if(truck.touches(a,p.height))return false;
    return true;
}
inline bool footprint(const World& w,Vec& a,const Profile& p,float pad=0){
    if(!w.terrain.contains(a.x,a.z,p.radius))return false;
    float base=w.terrain.ground(a.x,a.z);
    float ceiling=std::max(base,a.y)+p.step+.001f;
    a.y=base;
    auto support=[&](const Box& b){
        if(b.hi.y>a.y && b.hi.y<=ceiling && overlaps(b,a,p.radius+pad))a.y=b.hi.y;
    };
    w.terrain.nearby(a,support,p.radius+pad);
    for(auto& b:w.solids)support(b);
    return fits(w,a,p,pad);
}
inline Vec originFor(Vec a,const Profile& p){
    float unit=p.cell*width/4;
    return {(std::round(a.x/unit)-2)*unit,0,(std::round(a.z/unit)-2)*unit};
}
inline void extract(const World& w,Vec origin,const Profile& p,std::vector<Sample>& out,
                    const std::vector<Sample>* previous=nullptr,unsigned revision=0){
    out.clear();out.reserve(width*width);
    size_t cursor=0;
    for(unsigned short i=0;i<width*width;++i){
        Vec v=origin+Vec{(i%width+.5f)*p.cell,0,(i/width+.5f)*p.cell};
        if(previous){
            size_t begin=cursor;
            while(cursor<previous->size() && (*previous)[cursor].column==i)++cursor;
            auto& soil=*w.terrain.soil;
            if(soil.versionAt(v.x-.11f,v.z-.11f)<=revision && soil.versionAt(v.x+.11f,v.z-.11f)<=revision &&
               soil.versionAt(v.x-.11f,v.z+.11f)<=revision && soil.versionAt(v.x+.11f,v.z+.11f)<=revision){
                out.insert(out.end(),previous->begin()+begin,previous->begin()+cursor);
                continue;
            }
        }
        float price,pad=p.cell*.8f;
        for(auto& o:w.dynamic)
            if(openable(o,p) && distance(o.center,v)<o.half.x+p.cell+p.radius){pad=0;break;}
        if(!w.terrain.contains(v.x,v.z,p.radius))continue;
        v=ground(w,v);
        int type=surface(w,v,p,price);
        if(type>=0 && fits(w,v,p,pad))out.push_back({v.y,static_cast<unsigned char>(type+1),i});
        // Raised slabs and stair treads have their own support height, even
        // when another walkable span lies directly beneath them.
        for(auto& b:w.solids){
            if(b.hi.y<=v.y || !overlaps(b,v,p.radius))continue;
            Vec top{v.x,b.hi.y,v.z};
            if(fits(w,top,p,0))out.push_back({top.y,1,i});
        }
    }
}
struct Page {
    Vec origin;
    std::string profile;
    std::vector<Sample> spans;
};
struct Atlas : Topology {
    std::vector<Page> pages;
    size_t hits{};
};
// Close door thresholds temporarily and find enclosed walkable components.
// Exterior components touch the page edge and are deliberately discarded.
inline void interiors(Atlas& atlas,const Page& page,const Profile& p){
    std::array<int,width*width+1> first{};
    for(auto s:page.spans)++first[s.column+1];
    for(size_t i=1;i<first.size();++i)first[i]+=first[i-1];
    auto point=[&](Sample s){
        return page.origin+Vec{(s.column%width+.5f)*p.cell,s.floor,(s.column/width+.5f)*p.cell};
    };
    std::vector<unsigned char> used(page.spans.size());
    for(size_t i=0;i<used.size();++i){
        auto v=point(page.spans[i]);
        for(auto e:atlas.entrances)
            if(std::abs(e.y-v.y)<p.height && distance(e,v)<p.radius+p.cell)used[i]=1;
    }
    std::vector<int> flood;
    for(int i=0;i<int(used.size()) && atlas.rooms.size()<256;++i){
        if(used[i])continue;
        flood.clear();flood.push_back(i);used[i]=1;
        bool outside=false;Vec sum{};
        for(size_t j=0;j<flood.size();++j){
            auto s=page.spans[flood[j]];
            sum=sum+point(s);
            int c=s.column;
            if(c%width==0 || c%width==width-1 || c<width || c>=width*(width-1)){outside=true;continue;}
            for(int d:{1,-1,width,-width})for(int k=first[c+d];k<first[c+d+1];++k)
                if(!used[k] && std::abs(page.spans[k].floor-s.floor)<=p.step){
                    used[k]=1;flood.push_back(k);
                }
        }
        if(outside || flood.size()<4)continue;
        auto centre=sum*(1.f/flood.size());
        auto nearest=point(page.spans[i]);
        for(int k:flood){
            auto v=point(page.spans[k]);
            if(infantry::length(v-centre)<infantry::length(nearest-centre))nearest=v;
        }
        if(std::none_of(atlas.rooms.begin(),atlas.rooms.end(),[&](Vec v){return infantry::length(nearest-v)<p.cell;}))
            atlas.rooms.push_back(nearest);
    }
}
// RLE across contiguous columns of equal height and material. Validate all
// ranges before handing any data to Recast. Corrupt entries are disposable.
inline bool readPage(std::istream& in,std::vector<Sample>& out){
    int count;
    if(!(in>>count) || count<0 || count>width*width*32)return false;
    out.clear();out.reserve(count);
    while(int(out.size())<count){
        int i,n,type;float y;
        if(!(in>>i>>n>>type>>y) || i<0 || n<1 || n>width*width || i>width*width-n ||
           (!out.empty() && i<out.back().column) || n>count-int(out.size()) || type<1 || type>12 || !std::isfinite(y) || std::abs(y)>1e6f)return false;
        for(int j=0;j<n;j++)out.push_back({y,(unsigned char)type,(unsigned short)(i+j)});
    }
    return true;
}
inline void writePage(std::ostream& out,const std::vector<Sample>& spans){
    out<<spans.size()<<'\n'<<std::setprecision(9);
    for(size_t i=0;i<spans.size();){
        auto a=spans[i];size_t j=i+1;
        while(j<spans.size() && spans[j].floor==a.floor && spans[j].area==a.area &&
              spans[j].column==a.column+j-i)++j;
        out<<a.column<<' '<<j-i<<' '<<int(a.area)<<' '<<a.floor<<'\n';
        i=j;
    }
}
inline std::shared_ptr<Atlas> prepareAtlas(const World& scene,const Settings& settings,
        const std::filesystem::path& directory,bool publish=false){
    auto atlas=std::make_shared<Atlas>();
    auto w=scene;
    w.dynamic=w.initial;
    if(publish)std::filesystem::create_directories(directory);
    auto add=[&](Vec v,const Profile& p){
        auto origin=originFor(v,p);
        if(!w.terrain.contains(v.x,v.z,.001f))throw std::runtime_error("Navigation anchor outside terrain");
        for(auto& page:atlas->pages)if(page.origin==origin && page.profile==p.id)return;
        if(int(atlas->pages.size())>=p.tiles)return;
        auto& page=atlas->pages.emplace_back(Page{origin,p.id,{}});
        auto path=directory/(std::to_string(atlas->pages.size())+".nav");
        std::ifstream in(path);
        std::string key;Vec stored{};
        if(in>>key>>stored.x>>stored.z && key==p.id && stored==origin && readPage(in,page.spans)){
            ++atlas->hits;return;
        }
        extract(w,origin,p,page.spans);
        if(publish){
            std::ofstream file(path);
            file<<std::setprecision(9)<<p.id<<' '<<origin.x<<' '<<origin.z<<'\n';
            writePage(file,page.spans);
            file.close();
            if(!file)throw std::runtime_error("Cannot write navigation cache "+path.string());
        }
    };
    for(auto v:settings.preload)add(v,settings.profiles.front());
    for(size_t i=0;i<settings.patrol.size();++i)
        for(auto v:settings.patrol[i])add(v,settings.profiles[settings.assignment[i]]);
    if(atlas->pages.empty())add(w.start,settings.profiles.front());
    for(auto& o:w.initial)if(o.has(hinged) && atlas->entrances.size()<256){
        atlas->entrances.push_back(o.center-Vec{0,o.half.y,0});
        if(w.terrain.contains(o.center.x,o.center.z,.001f))add(o.center,settings.profiles.front());
    }
    atlas->rooms=settings.rooms;
    if(atlas->rooms.empty())for(auto& page:atlas->pages)
        if(page.profile==settings.profiles.front().id)interiors(*atlas,page,settings.profiles.front());
    return atlas;
}
}
