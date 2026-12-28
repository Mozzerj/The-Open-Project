// Shared by scripted routes, investigation and cover. Only physical map
// features and current terrain enter this planner. Never index actor positions.
#pragma once
#include "navigation_tiles.hpp"
namespace top::range::nav {
inline bool straight(const World& w,Vec a,Vec b,const Profile& p,float& cost){
    float length=distance(a,b);
    int n=std::max(1,int(std::ceil(length/std::min(.25f,p.cell))));
    if(n>512)return false;
    cost=0;
    float last=a.y;
    for(int j=1;j<=n;++j){
        Vec v=a+(b-a)*(float(j)/n);
        v.y=last;
        float price=0;
        if(!footprint(w,v,p) || std::abs(v.y-last)>std::max(p.step,p.grade*length/n)+.01f ||
           surface(w,v,p,price)<0)return false;
        cost+=price*length/n;last=v.y;
    }
    return std::abs(last-b.y)<=p.step+.05f;
}
// Bounded coarse A* for distant goals. Samples are indicative. Local
// clearance is mandatory even when a regional connection looks open.
struct Regional {
    struct Record {float cost;int parent;};
    std::vector<Record> rows;
    std::vector<std::pair<float,int>> heap;
    // Use the survey's spatial index to attach coarse nodes to nearby roads.
    static Vec anchor(const World& w,Vec v,float limit){
        auto map=w.soilArea.map;
        if(!map)return v;
        float x=v.x+map->originX,z=v.z+map->originZ;
        auto& graph=map->routes;
        auto best=limit*limit;
        for(int j=graph.cell(z-limit);j<=graph.cell(z+limit);++j)
            for(int i=graph.cell(x-limit);i<=graph.cell(x+limit);++i){
                auto bucket=graph.buckets.find(graph.key(i,j));
                if(bucket==graph.buckets.end())continue;
                for(auto id:bucket->second){
                    auto& edge=graph.spans[id];
                    float t=std::clamp(((x-edge.x)*edge.dx+(z-edge.z)*edge.dz)*edge.inv,0.f,1.f);
                    float a=edge.x+t*edge.dx,b=edge.z+t*edge.dz,d=length2(a-x,b-z);
                    if(d<best){best=d;v.x=a-map->originX;v.z=b-map->originZ;}
                }
            }
        return v;
    }
    struct Node {Vec pos;float weight;bool ready;};
    std::vector<Node> points;
    bool next(const World& w,Vec start,Vec goal,const Profile& p,Vec& via,int& expanded){
        constexpr int width=65,mid=width/2,root=mid*width+mid;
        float scale=std::max(p.region,distance(start,goal)/(mid-2));
        expanded=0;
        int end=root+int(std::round((goal.x-start.x)/scale))+width*int(std::round((goal.z-start.z)/scale));
        if(end==root){via=goal;return true;}
        points.assign(width*width,{});
        auto point=[&](int k){
            auto& node=points[k];
            if(!node.ready){
                Vec pos{start.x+(k%width-mid)*scale,0,start.z+(k/width-mid)*scale};
                if(k==end)pos=goal;
                else if(k!=root && p.road<1)pos=anchor(w,pos,std::min(55.f,scale*.32f));
                if(surface(w,pos,p,node.weight)<0)node.weight=-1;
                else pos=ground(w,pos);
                node.pos=pos;node.ready=true;
            }
            return node.pos;
        };
        auto estimate=[&](int k){return distance(point(k),goal)*std::min(1.f,p.road)*p.estimate;};
        rows.assign(width*width,{1e30f,-1});heap.clear();
        // Weight only the estimate. Reopening nodes must not re-expand
        // stale heap records when the heuristic is intentionally faster.
        auto push=[&](int k,float cost,int parent){
            rows[k]={cost,parent};heap.emplace_back(-cost-estimate(k),k);
            std::push_heap(heap.begin(),heap.end());
        };
        push(root,0,root);
        while(!heap.empty() && expanded<width*width){
            std::pop_heap(heap.begin(),heap.end());
            auto [neg,i]=heap.back();heap.pop_back();
            if(-neg>rows[i].cost+estimate(i)+.1f)continue;
            ++expanded;
            if(i==end){
                while(rows[i].parent!=root)i=rows[i].parent;
                via=ground(w,point(i));return true;
            }
            auto a=point(i);
            for(int shift:{1,-1,width,-width,width+1,width-1,-width+1,-width-1}){
                int j=i+shift;
                if(j<0 || j>=width*width || std::abs(j%width-i%width)>1 || rows[j].cost<=rows[i].cost)continue;
                Vec b=point(j);
                float weight=points[j].weight;
                if(weight<0)continue;
                auto length=distance(a,b);
                if(std::abs(a.y-b.y)>length*p.grade)continue;
                if(rows[i].cost+(weight+std::min(1.f,p.road))*.5f*length>=rows[j].cost)continue;
                Vec middle=(a+b)*.5f;
                float price;
                if(surface(w,middle,p,price)<0)continue;
                float h=w.terrain.ground(middle.x,middle.z);
                if(std::max(std::abs(h-a.y),std::abs(h-b.y))>length*.5f*p.grade)continue;
                float cost=rows[i].cost+(weight+price)*.5f*length;
                if(cost<rows[j].cost)push(j,cost,i);
            }
        }
        return false;
    }
};
struct Cache {
    std::shared_ptr<const Topology> topology;
    struct Entry {
        Vec origin;
        std::string profile;
        Tile mesh;
        int64_t use;
        unsigned revision;
        int64_t weather;
        std::vector<PhysicalObject> blockers;
        std::vector<infantry::Frame> vehicles;
        std::vector<Sample> terrain;
    };
    struct Leg {int group,team;const Profile* profile;Vec start,goal,via;};
    std::vector<Leg> legs;
    std::vector<Entry> tiles;
    std::vector<Sample> samples;
    Regional regional;
    unsigned hits{},built{},loaded{},completed{},deferred{},sharedRoutes{};
    // Reconstruct the queue from persistent requests. A work grant is valid
    // only for this tick and expires automatically on controller handover.
    std::vector<size_t> queue,searches;
    std::vector<unsigned char> grants;
    struct Neighbour {int x,z;size_t slot;};
    std::vector<Neighbour> grid;
    static int bucket(float x){return int(std::floor(x/5));}
    template<class Visit> void neighbours(Vec at,float radius,Visit visit)const{
        for(int x=bucket(at.x-radius);x<=bucket(at.x+radius);++x){
            std::pair key{x,bucket(at.z-radius)};
            auto it=std::lower_bound(grid.begin(),grid.end(),key,[](auto row,auto k){
                return std::pair{row.x,row.z}<k;
            });
            for(;it!=grid.end() && it->x==x && it->z<=bucket(at.z+radius);++it)
                if(visit(it->slot))return;
        }
    }
    void begin(const Settings& settings,const std::vector<Route>& routes,int64_t now){
        grid.clear();legs.clear();queue.clear();searches.clear();grants.assign(routes.size(),0);
        for(size_t i=0;i<routes.size();++i){
            auto& r=routes[i];
            if(r.status==Status::queued && r.submitted>=now-1)
                (r.complex?searches:queue).push_back(i);
            if(r.active>=0 && r.active>=now-1 && r.status!=Status::failed && r.status!=Status::reached)
                grid.push_back({bucket(r.last.x),bucket(r.last.z),i});
        }
        std::sort(grid.begin(),grid.end(),[](auto a,auto b){
            if(a.x!=b.x)return a.x<b.x;
            return a.z!=b.z?a.z<b.z:a.slot<b.slot;
        });
        auto grant=[&](auto& pending,int cap){
            auto n=std::min(pending.size(),size_t(cap));
            auto score=[&](size_t i){return routes[i].requested-int64_t(settings.age)*routes[i].priority;};
            std::partial_sort(pending.begin(),pending.begin()+n,pending.end(),[&](auto a,auto b){
                return score(a)!=score(b)?score(a)<score(b):a<b;
            });
            for(size_t i=0;i<n;++i)grants[pending[i]]=1;
        };
        grant(queue,settings.quota);grant(searches,settings.searches);
    }
    bool admit(Route& r,size_t index,int64_t now,int priority){
        if(r.requested<0 || r.submitted<now-1)r.requested=now;
        r.submitted=now;r.priority=priority;
        if(index>=grants.size() || !grants[index]){
            r.status=Status::queued;++deferred;return false;
        }
        grants[index]=0;
        r.progress+=std::max<int64_t>(0,now-r.requested);
        r.requested=-1;++completed;return true;
    }
    bool operator==(const Cache&)const{return true;}
    std::vector<PhysicalObject> nearby;
    std::vector<infantry::Frame> vehicles;
    Tile get(const World& w,Vec a,const Profile& p,int64_t now){
        auto origin=originFor(a,p);
        auto entry=std::find_if(tiles.begin(),tiles.end(),[&](auto& e){return e.origin==origin && e.profile==p.id;});
        float size=p.cell*width;
        auto local=[&](Vec v,float extra){
            return std::max(std::abs(v.x-origin.x-size*.5f),std::abs(v.z-origin.z-size*.5f))<=size*.5f+extra+p.radius+p.cell;
        };
        nearby.clear();vehicles.clear();
        for(auto& o:w.dynamic)if(local(o.center,o.half.x+o.half.z))nearby.push_back(o);
        auto vehicle=[&](const Truck& truck){
            if(local(truck.body.pose.o,truck.spec().halfWidth+truck.spec().halfLength+3))vehicles.push_back(truck.body.pose);
            for(auto& piece:truck.loose)if(local(piece.body.pose.o,infantry::length(truck.spec().damage.zones[piece.root].half)))
                vehicles.push_back(piece.body.pose);
        };
        if(w.truck)vehicle(*w.truck);
        for(auto& t:w.otherVehicles)vehicle(t);
        auto soil=w.terrain.soil;
        unsigned version=soil?soil->revision:0;
        if(version && soil->regional())
            version=soil->versionFor(int(std::floor(origin.x)),int(std::floor(origin.z)),int(std::ceil(size))+8,8);
        int64_t weather=soil && soil->weather.layout?soil->weather.step+1:0;
        if(entry!=tiles.end() && entry->revision==version && entry->weather==weather &&
           entry->blockers==nearby && entry->vehicles==vehicles){
            entry->use=now;++hits;return entry->mesh;
        }
        const std::vector<Sample>* input=nullptr;
        if(w.navigation && !weather && !version && vehicles.empty() && !soil &&
           w.dynamic.size()==w.initial.size() && std::equal(w.dynamic.begin(),w.dynamic.end(),w.initial.begin())){
            for(auto& page:w.navigation->pages)if(page.profile==p.id && page.origin==origin){
                input=&page.spans;++loaded;break;
            }
        }
        if(!input){
            bool repair=soil && soil->regional() && entry!=tiles.end() && !entry->terrain.empty() &&
                entry->revision<version && entry->weather==weather &&
                entry->blockers==nearby && entry->vehicles==vehicles;
            extract(w,origin,p,samples,repair?&entry->terrain:nullptr,repair?entry->revision:0);
            if(repair && samples==entry->terrain){
                entry->revision=version;entry->use=now;++hits;return entry->mesh;
            }
            input=&samples;
        }
        auto result=bake(origin,width,p,*input);
        ++built;
        if(entry==tiles.end()){
            if(int(tiles.size())<p.tiles){tiles.emplace_back();entry=tiles.end()-1;}
            else entry=std::min_element(tiles.begin(),tiles.end(),[](auto& x,auto& y){return x.use<y.use;});
        }
        entry->origin=origin;entry->profile=p.id;entry->mesh=result;entry->use=now;
        entry->revision=version;entry->weather=weather;
        entry->blockers=nearby;entry->vehicles=vehicles;
        if(soil)entry->terrain=*input;
        else entry->terrain.clear();
        return result;
    }
    bool plan(const World& w,Vec start,Vec goal,const Profile& p,Route& out,int64_t now,int group=-1,int team=-1,bool allowSearch=true){
        out.corners.clear();out.cursor=out.nodes=0;out.cost=0;
        if(!w.terrain.contains(goal.x,goal.z,p.radius))return false;
        Vec via=out.elevated?goal:ground(w,goal);
        float reach=p.cell*width*.30f;
        if(distance(start,via)>p.region){
            if(out.validUntil>now && distance(start,out.via)>reach)via=out.via;
            else{
                auto found=std::find_if(legs.begin(),legs.end(),[&](auto& leg){
                    return leg.group==group && leg.team==team && leg.profile==&p &&
                        distance(start,leg.start)<reach && distance(goal,leg.goal)<reach &&
                        std::abs(goal.y-leg.goal.y)<p.step+.01f;
                });
                if(found!=legs.end()){via=found->via;++sharedRoutes;}
                else {
                    if(!allowSearch){out.complex=true;return false;}
                    if(!regional.next(w,start,via,p,via,out.nodes))return false;
                    if(group>=0)legs.push_back({group,team,&p,start,goal,via});
                }
                out.via=via;out.validUntil=now+p.regionalTicks;
            }
        }
        float length=distance(start,via);
        bool intermediate=length>reach;
        if(intermediate)via=ground(w,start+(via-start)*(reach/length));
        float cost=0;
        bool clear=straight(w,start,via,p,cost);
        float base=1,end=1;
        if(intermediate || (clear && cost>distance(start,via)*p.threshold)){
            // Uniform snow alone should not force a polygon search. A more
            // costly strip between the endpoints still triggers one.
            surface(w,start,p,base);
            if(clear)surface(w,via,p,end);
        }
        if(clear && cost<=distance(start,via)*p.threshold*std::min(base,end)){
            out.corners.push_back(via);out.cost=cost;return true;
        }
        if(!allowSearch){out.complex=true;return false;}
        // Try a small, clear heading change outdoors before building a tile.
        // Keep the final destination exact and require progress towards it.
        if(intermediate && !clear){
            Vec d=via-start;
            for(float side:{.25f,-.25f,.5f,-.5f}){
                Vec v=start+Vec{d.x*.8f-d.z*side,0,d.z*.8f+d.x*side};
                if(!w.terrain.contains(v.x,v.z,p.radius) || distance(v,goal)>=distance(start,goal))continue;
                v=ground(w,v);
                float price;
                if(straight(w,start,v,p,price) && price<=distance(start,v)*p.threshold*std::max(1.f,base)){
                    out.corners.push_back(v);out.cost=price;return true;
                }
            }
        }
        // Compare short alternatives on variable ground before paying for
        // polygon construction. Both halves must have actual clearance.
        if(clear && w.terrain.soil && distance(start,via)>p.cell){
            Vec d=via-start,mid=(start+via)*.5f;
            float best=cost;
            Vec bend{};
            for(float side:{.22f,-.22f}){
                Vec v=mid+Vec{-d.z*side,0,d.x*side};
                if(!w.terrain.contains(v.x,v.z,p.radius))continue;
                v=ground(w,v);
                float a,b;
                if(straight(w,start,v,p,a) && straight(w,v,via,p,b) && a+b<best){
                    best=a+b;bend=v;
                }
            }
            if(best<cost)out.corners.push_back(bend);
            out.corners.push_back(via);out.cost=best;return true;
        }
        auto mesh=get(w,start,p,now);
        auto connect=[&](Vec destination){
            out.cost=0;out.corners.clear();
            if(!path(mesh,start,destination,p,out.corners,out.nodes))return false;
            Vec last=start;
            for(auto& v:out.corners){
                float price;
                if(!footprint(w,v,p) || !straight(w,last,v,p,price))return false;
                out.cost+=price;last=v;
            }
            return true;
        };
        if(connect(via) && (!clear || out.cost<cost))return true;
        out.corners.clear();
        if(clear){out.corners.push_back(via);out.cost=cost;return true;}
        // A regional heading can intersect a trunk or ditch. Adjust only
        // intermediate points. Never report arrival beside a blocked goal.
        if(intermediate){
            Vec d=via-start;
            for(float angle:{.26f,-.26f,.52f,-.52f,.95f,-.95f,1.4f,-1.4f}){
                float c=std::cos(angle)*.8f,s=std::sin(angle)*.8f;
                Vec v=start+Vec{d.x*c-d.z*s,0,d.z*c+d.x*s};
                if(!w.terrain.contains(v.x,v.z,p.radius))continue;
                v=ground(w,v);
                if(straight(w,start,v,p,cost)){
                    out.corners.assign(1,v);out.cost=cost;return true;
                }
                if(connect(v))return true;
            }
        }
        out.corners.clear();return false;
    }
};
}
