// Shared by scripted routes, investigation and cover. Only physical map
// features and current terrain enter this planner. Never index actor positions.
#pragma once
#include "navmesh.hpp"
#include "../../range/world.hpp"
#include <algorithm>
namespace top::range::nav {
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
    cost=p.costs[type]+mat.drag*p.drag;
    return type;
}
inline bool openable(const PhysicalObject& o,const Profile& p){
    return p.doors && !p.vehicle && o.has(hinged) && !o.locked && !o.secured && (o.yaw<.08f || o.driving);
}
inline bool footprint(const World& w,Vec& a,const Profile& p,float pad=0){
    if(!w.terrain.contains(a.x,a.z,p.radius))return false;
    a=ground(w,a);
    float floor=a.y;
    float r=p.radius+pad;
    auto overlap=[&](const Box& b){
        auto dx=a.x-std::clamp(a.x,b.lo.x,b.hi.x),dz=a.z-std::clamp(a.z,b.lo.z,b.hi.z);
        return length2(dx,dz)<r*r;
    };
    bool blocked=false;
    auto box=[&](const Box& b){
        if(b.hi.y<=floor || b.lo.y>=floor+p.height || !overlap(b))return;
        if(b.hi.y<=floor+p.step)a.y=std::max(a.y,b.hi.y);
        else blocked=true;
    };
    w.terrain.nearby(a,box);
    for(auto& b:w.solids)box(b);
    if(blocked)return false;
    for(auto& o:w.dynamic)if(!openable(o,p) && o.touches(a,p.height,r))return false;
    if(w.truck && w.truck->touches(a,p.height))return false;
    for(auto& truck:w.otherVehicles)if(truck.touches(a,p.height))return false;
    return true;
}
inline bool straight(const World& w,Vec a,Vec b,const Profile& p,float& cost){
    float length=distance(a,b);
    int n=std::max(1,int(std::ceil(length/std::min(.25f,p.cell))));
    if(n>512)return false;
    cost=0;
    float last=a.y;
    for(int j=1;j<=n;++j){
        Vec v=a+(b-a)*(float(j)/n);
        float price=0;
        if(!footprint(w,v,p) || std::abs(v.y-last)>std::max(p.step,p.grade*length/n)+.01f ||
           surface(w,v,p,price)<0)return false;
        cost+=price*length/n;last=v.y;
    }
    return true;
}
// Bounded coarse A* for distant goals. Samples are indicative. Local
// clearance is mandatory even when a regional connection looks open.
struct Regional {
    struct Record {float cost;int parent;};
    std::vector<Record> rows;
    std::vector<std::pair<float,int>> heap;
    bool next(const World& w,Vec start,Vec goal,const Profile& p,Vec& via,int& expanded){
        constexpr int width=65,mid=width/2,root=mid*width+mid;
        float scale=std::max(p.region,distance(start,goal)/(mid-2));
        auto point=[&](int k){return Vec{start.x+(k%width-mid)*scale,0,start.z+(k/width-mid)*scale};};
        int end=root+int(std::round((goal.x-start.x)/scale))+width*int(std::round((goal.z-start.z)/scale));
        if(end==root){via=goal;return true;}
        rows.assign(width*width,{1e30f,-1});heap.clear();
        auto push=[&](int k,float cost,int parent){
            rows[k]={cost,parent};heap.emplace_back(-cost-distance(point(k),point(end)),k);
            std::push_heap(heap.begin(),heap.end());
        };
        push(root,0,root);
        while(!heap.empty() && expanded<width*width){
            std::pop_heap(heap.begin(),heap.end());
            auto [neg,i]=heap.back();heap.pop_back();
            if(-neg>rows[i].cost+distance(point(i),point(end))+.1f)continue;
            ++expanded;
            if(i==end){
                while(rows[i].parent!=root)i=rows[i].parent;
                via=ground(w,point(i));return true;
            }
            auto a=ground(w,point(i));
            for(int shift:{1,-1,width,-width,width+1,width-1,-width+1,-width-1}){
                int j=i+shift;
                if(j<0 || j>=width*width || std::abs(j%width-i%width)>1 || rows[j].cost<=rows[i].cost)continue;
                Vec b=point(j);
                float weight;
                if(surface(w,b,p,weight)<0)continue;
                b=ground(w,b);
                auto length=distance(a,b);
                if(std::abs(a.y-b.y)>length*p.grade)continue;
                float cost=rows[i].cost+weight*length;
                if(cost<rows[j].cost)push(j,cost,i);
            }
        }
        return false;
    }
};
struct Cache {
    // Overlap adjacent local tiles so short routes can cross a cell boundary.
    struct Entry {
        Vec origin;
        std::string profile;
        Tile mesh;
        int64_t use;
        std::vector<Sample> inputs;
        std::vector<PhysicalObject> blockers;
        bool fixed;
    };
    std::vector<Entry> tiles;
    std::vector<Sample> samples;
    Regional regional;
    bool operator==(const Cache&)const{return true;}
    static constexpr int width=80;
    Tile get(const World& w,Vec a,const Profile& p,int64_t now){
        float unit=p.cell*width/4;
        Vec origin{(std::round(a.x/unit)-2)*unit,0,(std::round(a.z/unit)-2)*unit};
        auto entry=std::find_if(tiles.begin(),tiles.end(),[&](auto& e){return e.origin==origin && e.profile==p.id;});
        bool fixed=!w.terrain.soil && !w.truck && w.otherVehicles.empty() && !w.terrain.streamed;
        std::vector<PhysicalObject> blockers;
        if(fixed){
            for(auto& o:w.dynamic){
                float margin=o.half.x+o.half.z+p.radius+p.cell;
                if(std::abs(o.center.x-origin.x-2*unit)<=2*unit+margin &&
                   std::abs(o.center.z-origin.z-2*unit)<=2*unit+margin)blockers.push_back(o);
            }
            if(entry!=tiles.end() && entry->fixed && entry->blockers==blockers){
                entry->use=now;return entry->mesh;
            }
        }
        samples.clear();samples.reserve(width*width);
        for(int z=0;z<width;++z)for(int x=0;x<width;++x){
            Vec v=origin+Vec{(x+.5f)*p.cell,0,(z+.5f)*p.cell};
            float price;
            // Keep a narrow open portal in the mesh. Every final segment
            // still has to clear the character's full physical radius.
            float pad=p.cell*.8f;
            for(auto& o:w.dynamic)
                if(openable(o,p) && distance(o.center,v)<o.half.x+p.cell+p.radius){pad=0;break;}
            int type=footprint(w,v,p,pad)?surface(w,v,p,price):-1;
            samples.push_back({v.y,static_cast<unsigned char>(type+1)});
        }
        // Derived tiles must give the same answer after a checkpoint reload.
        if(entry!=tiles.end() && std::equal(samples.begin(),samples.end(),entry->inputs.begin(),
            [](Sample a,Sample b){return a.area==b.area && (!a.area || a.floor==b.floor);})){
            entry->blockers=std::move(blockers);entry->fixed=fixed;
            entry->use=now;return entry->mesh;
        }
        auto result=bake(origin,width,p,samples);
        if(entry==tiles.end()){
            if(int(tiles.size())<p.tiles){tiles.push_back({origin,p.id,result,now,samples,std::move(blockers),fixed});return result;}
            entry=std::min_element(tiles.begin(),tiles.end(),[](auto& x,auto& y){return x.use<y.use;});
        }
        *entry={origin,p.id,result,now,samples,std::move(blockers),fixed};return result;
    }
    bool plan(const World& w,Vec start,Vec goal,const Profile& p,Route& out,int64_t now){
        out.corners.clear();out.cursor=out.nodes=0;out.cost=0;
        if(!w.terrain.contains(goal.x,goal.z,p.radius))return false;
        Vec via=ground(w,goal);
        float reach=p.cell*width*.30f;
        if(distance(start,via)>p.region && !regional.next(w,start,via,p,via,out.nodes))return false;
        float length=distance(start,via);
        if(length>reach)via=ground(w,start+(via-start)*(reach/length));
        float cost=0;
        bool clear=straight(w,start,via,p,cost);
        if(clear && cost<=distance(start,via)*1.25f){
            out.corners.push_back(via);out.cost=cost;return true;
        }
        auto mesh=get(w,start,p,now);
        if(!path(mesh,start,via,p,out.corners,out.nodes)){
            if(!clear)return false;
            out.corners.push_back(via);
        }
        Vec last=start;
        for(auto& v:out.corners){
            v=ground(w,v);
            if(!straight(w,last,v,p,cost))return false;
            out.cost+=cost;last=v;
        }
        return true;
    }
};
}
