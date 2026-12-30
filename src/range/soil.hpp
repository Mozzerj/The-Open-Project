// Wheel and foot contacts update this ground state. The terrain renderer reads the resulting ruts.
// Material profiles set ground response. Sparse tiles allocate samples only where the ground changes.
#pragma once
#include "../engine/core/memory.hpp"
#include "impact_material.hpp"
#include "weather.hpp"
#include <map>
#include <set>
#include <bit>
#include <vector>
#include <span>

namespace top::range {
struct SoilArea {
    int x{},z{},columns{},rows{};
    std::vector<SurfaceType> surfaces;
    float (*height)(int,int){};
    SurfaceType (*classify)(float,float){};
    bool relief{},deformable=true; // Mission policy only gates contact writes.
    const SoilMap* map{}; // Owned by the immutable active Plan.
    std::shared_ptr<const WeatherLayout> climate{};
    bool enabled() const {return climate || map || !surfaces.empty();}
    bool surveyed(float a,float b) const {
        return map && !contains(a,b) && map->contains(a,b);
    }
    const SoilColumn* column(float a,float b,RoadNetwork::Sample* route=nullptr) const {
        if(!surveyed(a,b)) return nullptr;
        return &map->at(a+map->originX,b+map->originZ,route);
    }
    float base(int x,int z) const {
        if(!height) return 0;
        int i=this->x+x/10,j=this->z+z/10;
        float u=(x%10)*.1f,v=(z%10)*.1f;
        float a=height(i,j),b=height(i+1,j+1);
        return u>=v ? a*(1-u)+height(i+1,j)*(u-v)+b*v
                    : a*(1-v)+height(i,j+1)*(v-u)+b*u;
    }
    bool contains(float a,float b) const { return a>=x && b>=z && a<x+columns*8 && b<z+rows*8; }
    SurfaceType material(float a,float b) const {
        if(auto c=column(a,b)) return c->cover;
        if(!contains(a,b)) return SurfaceType::concrete;
        if(classify) return classify(a,b);
        return surfaces.at(int((b-z)/8)*columns+int((a-x)/8));
    }
    bool operator==(const SoilArea&) const = default;
};
struct SoilNode {
    // Millimetres and thousandths. Only changed nodes are persisted.
    int depth{},packing{},churn{};
    int snow{}; // Temporary reduction in loose depth (mm). Negative at displaced banks.
    // One-based weather hour. Zero also decodes pre-vegetation saves.
    unsigned lastPass{};
    float flattened(std::int64_t step,float hours) const {
        if(!lastPass || hours<=0) return 0;
        double age=double(step)/Weather::perHour-(lastPass-1);
        return saturate(float(1-age/hours));
    }
    // Reuse persistent compaction and shear instead of a second trail map.
    float wear() const {return saturate((packing+.5f*churn-100)/680.f);}
    float support(SoilProfile m) const {
        // Packing strengthens the bed. Remoulding mainly weakens wet soil.
        return m.strength*(1+.0015f*packing*(1-.9f*m.moisture)-.00042f*churn*m.moisture);
    }
    bool operator==(const SoilNode&) const = default;
};
struct ContactPatch {
    Vec at,forward;
    float length,width,newtons,sliding,seconds;
    float pressure() const { return .001f*newtons/(length*width); }
};
struct Soil {
    static constexpr int side=80;
    struct Tile {
        // Sorted local offsets keep lightly touched tiles small without
        // allocating a tree node for every centimetre-scale contact.
        std::vector<std::pair<int,SoilNode>> nodes;
        SoilNode get(int i) const {
            auto it=std::lower_bound(nodes.begin(),nodes.end(),i,[](auto& p,int n){return p.first<n;});
            return it==nodes.end() || it->first!=i ? SoilNode{} : it->second;
        }
        void set(int i,SoilNode n) {
            auto it=std::lower_bound(nodes.begin(),nodes.end(),i,[](auto& p,int k){return p.first<k;});
            if(it!=nodes.end() && it->first==i) {
                if(n==SoilNode{}) nodes.erase(it); else it->second=n;
            } else if(n!=SoilNode{}) nodes.insert(it,{i,n});
        }
        bool operator==(const Tile&) const = default;
    };
    struct Dirty {
        int x0=side,z0=side,x1=0,z1=0;
        unsigned revision{};
        void include(int x,int z,unsigned next) {
            if(revision!=next) *this={x,z,x,z,next};
            else {
                x0=std::min(x0,x); x1=std::max(x1,x);
                z0=std::min(z0,z); z1=std::max(z1,z);
            }
        }
        bool operator==(const Dirty&) const = default;
    };
    SoilArea area;
    Weather weather;
    // Group signed snow marks by climate cell, including split border tiles.
    // The index is derived, rebuilt on load and never saved as history.
    std::map<int,std::set<std::uint64_t>> prints;
    std::int64_t environmentTicks{};
    void indexSnow(int k,int i,int before,int after) {
        if(!weather.layout || bool(before)==bool(after)) return;
        auto p=position(k,i);
        int cell=weather.layout->index(p.x,p.z);
        auto id=std::uint64_t(k)*side*side+i;
        if(after) prints[cell].insert(id);
        else if(auto it=prints.find(cell);it!=prints.end()) {
            it->second.erase(id);
            if(it->second.empty()) prints.erase(it);
        }
    }
    void start(const SoilArea& source) {
        area=source;
        weather.begin(area.climate);
    }
    std::map<int,Tile> tiles;
    BufferUsage nodeUsage;
    // Count sparse payloads incrementally. Sampling must never scan campaign history.
    void storeNode(int key,int index,SoilNode value) {
        auto& tile=tiles[key];
        using Node=std::pair<int,SoilNode>;
        auto live=nodeUsage.live-tile.nodes.size()*sizeof(Node);
        auto reserved=nodeUsage.reserved-tile.nodes.capacity()*sizeof(Node);
        tile.set(index,value);
        if(tile.nodes.empty()) tiles.erase(key);
        else {
            live+=tile.nodes.size()*sizeof(Node);
            reserved+=tile.nodes.capacity()*sizeof(Node);
        }
        nodeUsage.observe(live,reserved);
    }
    std::map<int,Dirty> changed;
    // Keep random access for render and collision readers. Publish only this
    // commit's distinct keys to the host, including clears of the final node.
    std::vector<int> writing,published;
    void mark(int key,int x,int z) {
        auto& b=changed[key];
        if(b.revision!=revision+1) writing.push_back(key);
        b.include(x,z,revision+1);
    }
    void publish() {
        published.clear();
        if(writing.empty()) return;
        published.swap(writing);
        ++revision;
    }
    // Collision consumes only bed depth. Keep visual and network revisions intact.
    // Remember the previous edit so a reader missing an update can resample safely.
    struct BedEdit : Dirty {
        unsigned previous{};
    };
    std::map<int,BedEdit> bedEdits;
    unsigned restoreEpoch{};
    void markBed(int tile,int x,int z) {
        auto& b=bedEdits[tile];
        if(b.revision!=revision+1) b.previous=b.revision;
        b.include(x,z,revision+1);
    }
    std::vector<ContactPatch> pending;
    unsigned revision{};
    bool operator==(const Soil& other) const {
        return environmentTicks==other.environmentTicks && area==other.area && weather==other.weather && tiles==other.tiles && revision==other.revision;
    }
    int key(int x,int z) const { return x/side+(z/side)*area.columns; }
    int index(int x,int z) const { return x%side+side*(z%side); }
    bool interior(int x,int z) const { return x>0 && z>0 && x<side*area.columns && z<side*area.rows; }
    SoilNode node(int x,int z) const {
        if(!interior(x,z)) return {};
        auto t=tiles.find(key(x,z));
        return t==tiles.end() ? SoilNode{} : t->second.get(index(x,z));
    }
    float elevation(int x,int z) const { return area.base(x,z)-.001f*node(x,z).depth; }
    float ground(float a,float b) const {
        float u=(a-area.x)*10,v=(b-area.z)*10;
        int x=int(std::floor(u)),z=int(std::floor(v));
        u-=x; v-=z;
        float l=elevation(x,z),r=elevation(x+1,z+1);
        return u>=v ? l*(1-u)+elevation(x+1,z)*(u-v)+r*v
                    : l*(1-v)+elevation(x,z+1)*(v-u)+r*u;
    }
    // Traverse cell edges and the diagonal of each pair of triangles.
    float trace(Vec eye,Vec dir,float limit,float minimum) const {
        float a=minimum,b=limit;
        auto clip=[&](float o,float d,float lo,float hi) {
            if(!d) return o>=lo && o<=hi;
            float l=(lo-o)/d,h=(hi-o)/d;
            if(l>h) std::swap(l,h);
            a=std::max(a,l); b=std::min(b,h);
            return a<=b;
        };
        if(!area.columns || !clip(eye.y,dir.y,-1.6f,.55f) ||
           !clip(eye.x,dir.x,float(area.x),float(area.x+8*area.columns)) ||
           !clip(eye.z,dir.z,float(area.z),float(area.z+8*area.rows))) return -1;
        auto gap=[&](float t) { Vec p=eye+dir*t; return p.y-ground(p.x,p.z); };
        float h=gap(a);
        while(a<b) {
            Vec p=eye+dir*a;
            float end=b;
            auto edge=[&](float x,float dx) {
                if(std::abs(dx)<1e-7f) return;
                float next=dx>0 ? std::floor(x*10+.0002f)+1 : std::ceil(x*10-.0002f)-1;
                end=std::min(end,a+(next*.1f-x)/dx);
            };
            edge(p.x,dir.x); edge(p.z,dir.z); edge(p.x-p.z,dir.x-dir.z);
            if(end<=a) end=std::nextafter(a,b);
            float g=gap(end);
            if(h==0) return a;
            if(h*g<=0) return a+(end-a)*h/(h-g);
            h=g; a=end;
        }
        return -1;
    }
    // Fine tiles occupy the original prefix. Survey tiles hold contact history
    // only, never a second copy of the collision mesh.
    bool regional() const {return area.map && !area.map->habitats.empty();}
    int fineCount() const {return area.columns*area.rows;}
    int surveyWidth() const {
        if(!area.map) return 0;
        if(regional()) return 2*area.map->half/8;
        int size=side*area.map->spacing();
        return (2*area.map->half+size-1)/size;
    }
    int tileCount() const {return fineCount()+surveyWidth()*surveyWidth();}
    std::pair<int,int> address(Vec p) const {
        auto& m=*area.map;
        if(regional()) {
            auto axis=[&](float v,int origin){
                return std::clamp(int(std::round(v*10))+(origin+m.half)*10,0,20*m.half-1);
            };
            int x=axis(p.x,m.originX),z=axis(p.z,m.originZ);
            return {fineCount()+x/side+surveyWidth()*(z/side),index(x,z)};
        }
        auto axis=[&](float v){return std::clamp(int((v+m.half)/m.spacing()),0,2*m.half/m.spacing()-1);};
        int x=axis(p.x+m.originX),z=axis(p.z+m.originZ);
        return {fineCount()+x/side+surveyWidth()*(z/side),index(x,z)};
    }
    SoilNode entry(int tile,int offset) const {
        auto t=tiles.find(tile);
        return t==tiles.end() ? SoilNode{} : t->second.get(offset);
    }
    void record(int tile,int offset,SoilNode n) {
        if(tile<fineCount()) {
            write(tile%area.columns*side+offset%side,tile/area.columns*side+offset/side,n);
            return;
        }
        auto old=entry(tile,offset);
        if(n==old) return;
        indexSnow(tile,offset,old.snow,n.snow);
        storeNode(tile,offset,n);
        int x=offset%side,z=offset/side;
        if(old.depth!=n.depth && regional()) {
            // The positive tile owns each seam. Mirror only the shared samples
            // into neighbouring collision bounds, including the diagonal corner.
            int w=surveyWidth(),col=(tile-fineCount())%w,row=(tile-fineCount())/w;
            for(int dz=0;dz<=(z==0 && row>0);++dz)
                for(int dx=0;dx<=(x==0 && col>0);++dx) {
                    int k=tile-dx-dz*w;
                    markBed(k,x+dx*side,z+dz*side);
                    // address() clamps the outermost map edge to its last sample.
                    if((x==side-1 && col==w-1) || (z==side-1 && row==w-1))
                        markBed(k,x+dx*side+(col==w-1 && x==side-1),z+dz*side+(row==w-1 && z==side-1));
                }
        }
        mark(tile,x,z);
    }
    SoilNode sample(Vec p) const {
        if(area.surveyed(p.x,p.z)) {
            auto [k,i]=address(p);
            return entry(k,i);
        }
        return node(int(std::round((p.x-area.x)*10)),int(std::round((p.z-area.z)*10)));
    }
    // Optional surface report for impacts. Tyres and feet never request it.
    struct Layers { SurfaceType exposed{}; float snow{},water{},ice{}; };
    SoilProfile profile(Vec p,float pressure=0,SoilNode* contact=nullptr,float* looseSnow=nullptr,Layers* layers=nullptr) const {
        // A surface lookup already resolves the road span. Use it for
        // drainage, rut depth and snow during this same pressure evaluation.
        RoadNetwork::Sample hit{};
        auto c=area.column(p.x,p.z,&hit);
        auto id=c ? c->cover : area.material(p.x,p.z);
        // Keep the lookup local to this one pressure evaluation. Traffic and
        // weather can change the next sample even at the same coordinates.
        SoilNode node{};
        bool sampled=false;
        auto state=[&]() -> const SoilNode& {
            if(!sampled) {node=sample(p);sampled=true;}
            return node;
        };
        if(weather.layout && id==SurfaceType::snow) id=weather.layout->thaw;
        auto result=c && (!weather.layout || c->cover!=SurfaceType::snow) ?
            c->resolve(.001f*state().depth,pressure) : materials()[int(id)];
        if(c && c->cover==SurfaceType::grass) {
            float wear=state().wear();
            result.grip=std::lerp(result.grip,materials()[int(SurfaceType::dirt)].grip,wear);
            result.drag=std::lerp(result.drag,materials()[int(SurfaceType::dirt)].drag,wear);
        }
        if(contact && (result.depth || looseSnow)) *contact=state();
        if(layers) {
            layers->exposed=id;
            if(c && c->subsoil>0 && result.depth && state().depth*.001f>=c->thickness)
                layers->exposed=c->base;
            if(layers->exposed==SurfaceType::grass && state().wear()>.6f) layers->exposed=SurfaceType::dirt;
        }
        if(!weather.layout) return result;
        auto& m=*weather.layout;
        auto& w=weather.at(p.x,p.z);
        float x=c ? p.x+area.map->originX : 0,z=c ? p.z+area.map->originZ : 0;
        float drainage=hit.drain;
        // Local drainage only redistributes the response to weather. The
        // regional reservoir remains the sole owner of stored precipitation.
        float retention=0;
        if(c && regional() && drainage<=0)
            retention=area.map->site(p.x+area.map->originX,p.z+area.map->originZ).wet;
        float sat=saturate(w.soil/m.capacity*(1-drainage+.55f*retention));
        float hollow=c && (drainage>0 || m.rutFill>0) ? std::max(0.f,area.map->routes.cut(hit,x,z))*1000 : 0;
        float depression=m.rutFill>0 ? std::max(0.f,state().depth+hollow) : std::max(0,state().depth)+hollow;
        auto film=w.film(depression,drainage,m.rutFill);
        float water=saturate((m.rutFill>0 ? film.liquid : w.pond*(1-drainage)+.4f*depression*sat)/30);
        if(result.depth) {
            float wet=saturate(sat+water*.35f);
            result.moisture=std::lerp(result.moisture,1.f,wet);
            result.strength*=std::lerp(1-.68f*wet,5.f,w.frost);
            result.depth*=1-.95f*w.frost;
            result.grip*=1-.32f*wet*(1-w.frost);
            result.drag*=1+1.6f*wet*(1-w.frost);
            // Churn survives in existing sparse tracks. The extra penalty
            // requires wet ground and recedes on drying or freezing.
            if(m.rainSoftening>0 && state().churn>0) {
                float loss=m.rainSoftening*(state().churn*.001f)*saturate((sat+water*.35f-.54f)*2.5f)*(1-w.frost);
                result.strength*=1-.65f*loss;
                result.grip*=1-.56f*loss;
                result.drag*=1+2.4f*loss;
            }
        }
        result.drag+=water*.045f;
        result.grip=std::lerp(result.grip,materials()[int(SurfaceType::ice)].grip,saturate((m.rutFill>0 ? film.frozen : w.ice)/5));
        float load=c && w.snow>0 ? area.map->loose(x,z,hit,(drainage>0 || m.rutFill>0) ? hollow : -1.f) : 1;
        if(looseSnow && c) *looseSnow=load;
        float snow=std::max(0.f,load*w.snow*m.snowRatio-state().snow);
        if(layers) {
            layers->snow=snow;
            layers->water=m.rutFill>0 ? film.liquid : w.pond*(1-drainage);
            layers->ice=m.rutFill>0 ? film.frozen : w.ice;
        }
        if(snow>0) {
            auto cover=materials()[int(SurfaceType::snow)];
            float fraction=saturate(snow/60);
            result.grip=std::lerp(result.grip,cover.grip,fraction);
            result.drag+=cover.drag*saturate(snow/300);
        }
        return result;
    }
    Skin impactSkin(Vec p,const Reactions& rules) const {
        Layers l;
        auto surface=profile(p,0,nullptr,nullptr,&l);
        if(l.snow>=rules.snow) return Skin::snow;
        if(l.water>=rules.water) return Skin::water;
        if(l.ice>=rules.ice) return Skin::ice;
        constexpr Skin roles[]{Skin::concrete,Skin::concrete,Skin::gravel,Skin::vegetation,Skin::soil,
            Skin::soil,Skin::mud,Skin::mud,Skin::sand,Skin::snow,Skin::ice,Skin::rock};
        auto skin=roles[int(l.exposed)];
        return skin==Skin::soil && surface.moisture>=rules.mud ? Skin::mud : skin;
    }
    void submit(ContactPatch p) {
        if(!area.deformable) return;
        if(!(p.length>0 && p.width>0 && p.seconds>0 && p.newtons>0)) return;
        if(!regional() && area.map && area.surveyed(p.at.x,p.at.z) && std::max(p.length,p.width)>area.map->spacing()) {
            // Large loads can span multiple remote samples. Divide both force
            // and area so each contact retains its original pressure.
            int rows=int(std::ceil(p.length/area.map->spacing()));
            int cols=int(std::ceil(p.width/area.map->spacing()));
            Vec f=infantry::unit({p.forward.x,0,p.forward.z}),r={f.z,0,-f.x};
            for(int i=0;i<rows;++i) for(int j=0;j<cols;++j) {
                Vec at=p.at+f*(p.length*((i+.5f)/rows-.5f))+r*(p.width*((j+.5f)/cols-.5f));
                pending.push_back({at,f,p.length/rows,p.width/cols,p.newtons/(rows*cols),p.sliding,p.seconds});
            }
            return;
        }
        if(p.newtons>0 && (profile(p.at).depth>0 || (weather.layout && weather.at(p.at.x,p.at.z).snow>0)))
            pending.push_back(p);
    }
    void write(int x,int z,SoilNode value) {
        if(!interior(x,z)) return;
        auto old=node(x,z);
        if(value==old) return;
        indexSnow(key(x,z),index(x,z),old.snow,value.snow);
        int owner=key(x,z);
        storeNode(owner,index(x,z),value);
        for(int dz=0;dz<=(z%side==0);++dz) for(int dx=0;dx<=(x%side==0);++dx) {
            int k=key(x-dx,z-dz);
            int i=x%side+dx*side,j=z%side+dz*side;
            if(value.depth!=old.depth) markBed(k,i,j);
            mark(k,i,j);
        }
    }
    static int compress(SoilNode& n,SoilProfile soil,float pressure,float step,float sliding) {
        float sink=pressure/(pressure+n.support(soil));
        float displacement=step*std::min(5.f,std::abs(sliding));
        float target=1000*soil.depth*saturate(sink*sink+.00018f*n.churn*soil.moisture);
        int limit=std::min(910,int(soil.depth*1000));
        int cut=std::clamp(int(std::round(std::max(0.f,target-n.depth)*saturate(step*2.1f+.38f*displacement))),
                           0,std::max(0,limit-n.depth));
        n.packing=std::min(1000,n.packing+int(1100*step*sink));
        n.churn=std::min(1000,n.churn+int(650*displacement*sink));
        n.depth+=cut;
        return cut;
    }
    // Keep seasonal compression separate from the permanent mineral rut.
    float pack(Vec at,SoilNode& n,float pressure,float seconds,float slip,float looseSnow=-1) const {
        if(!weather.layout) return pressure;
        auto& m=*weather.layout;
        float depth=weather.at(at.x,at.z).snow*m.snowRatio;
        if(depth>0 && regional()) {
            float x=at.x+area.map->originX,z=at.z+area.map->originZ;
            depth*=looseSnow>=0 ? looseSnow : area.map->loose(x,z,area.map->routes.at(x,z));
        }
        if(depth<1) return pressure;
        float fraction=pressure/(pressure+m.packPressure);
        float target=std::min(4000.f,depth*(.45f+.35f*fraction));
        n.snow+=int(std::round(std::max(0.f,target-n.snow)*saturate(seconds*(5+std::abs(slip))*fraction)));
        return pressure/(1+std::max(0.f,depth-n.snow)/100);
    }
    void deposit(int x,int z,SoilNode n) {
        if(interior(x,z)) {write(x,z,n);return;}
        if(!regional()) return;
        auto [k,i]=address({area.x+x*.1f,0,area.z+z*.1f});
        record(k,i,n);
    }
    // Same triangle diagonal as Jolt. A shared edge belongs to the positive tile.
    float depression(float x,float z) const {
        if(!regional() || tiles.empty()) return 0;
        int i=int(std::floor(x*10)),j=int(std::floor(z*10));
        float a=x*10-i,b=z*10-j;
        auto depth=[&](int u,int v){return .001f*sample({.1f*u,0,.1f*v}).depth;};
        return a>=b ? depth(i,j)*(1-a)+depth(i+1,j)*(a-b)+depth(i+1,j+1)*b :
                      depth(i,j)*(1-b)+depth(i,j+1)*(b-a)+depth(i+1,j+1)*a;
    }
    unsigned versionAt(float x,float z) const {
        auto it=changed.find(address({x,0,z}).first);
        return it==changed.end()?0:it->second.revision;
    }
    unsigned versionFor(int x,int z,int width,int halo=0) const {
        unsigned value=0;
        for(int j=z-halo;j<=z+width;j+=8) for(int i=x-halo;i<=x+width;i+=8)
            value=std::max(value,versionAt(float(i),float(j)));
        return value;
    }
    void press(const ContactPatch& p) {
        if(!area.deformable) return;
        if(!regional() && area.surveyed(p.at.x,p.at.z)) {
            auto [k,i]=address(p.at);
            auto n=entry(k,i);
            float pressure=pack(p.at,n,p.pressure(),p.seconds,p.sliding);
            auto layer=profile(p.at,pressure);
            if(layer.depth) compress(n,layer,pressure,p.seconds,p.sliding);
            record(k,i,n);
            return;
        }
        Vec f=infantry::unit({p.forward.x,0,p.forward.z}),r={f.z,0,-f.x};
        float pressure=p.pressure();
        int cx=int(std::round((p.at.x-area.x)*10)),cz=int(std::round((p.at.z-area.z)*10));
        int radius=int(std::ceil(5*(p.length+p.width)))+1;
        for(int z=cz-radius;z<=cz+radius;++z) for(int x=cx-radius;x<=cx+radius;++x) {
            Vec at={area.x+x*.1f,0,area.z+z*.1f};
            Vec d=at-p.at;
            float u=infantry::dot(d,r),v=infantry::dot(d,f);
            float coverage=saturate((.5f*p.width+.055f-std::abs(u))*10)*
                           saturate((.5f*p.length+.055f-std::abs(v))*10);
            // Reject the empty corners before route, weather and bed queries.
            if(!coverage) continue;
            if(!interior(x,z) && !(regional() && area.surveyed(at.x,at.z))) continue;
            SoilNode n{};
            float looseSnow=-1;
            auto soil=profile(at,0,&n,&looseSnow);
            if(!soil.depth && !weather.layout) continue;
            int previous=n.snow;
            float transmitted=pack(at,n,pressure,coverage*p.seconds,p.sliding,looseSnow);
            int displacement=(n.snow-previous)/3;
            int cut=soil.depth ? compress(n,soil,transmitted,coverage*p.seconds,p.sliding) : 0;
            if(regional() && weather.layout && coverage>.2f && (n.depth || n.packing || n.churn))
                n.lastPass=unsigned(std::min<std::int64_t>(524287,1+weather.step/Weather::perHour));
            deposit(x,z,n);
            // Part of the displaced volume forms a shoulder. The rest compacts.
            if(cut>=3 || displacement) {
                float offset=(u<0 ? -1.f : 1.f)*(.5f*p.width+.11f)-u;
                int i=x+int(std::round(r.x*offset*10)),j=z+int(std::round(r.z*offset*10));
                Vec bank={area.x+.1f*i,0,area.z+.1f*j};
                if(!interior(i,j) && !(regional() && area.surveyed(bank.x,bank.z))) continue;
                auto ridge=sample(bank);
                if(displacement) ridge.snow=std::max(-4000,ridge.snow-displacement);
                if(cut>=3 && profile({area.x+.1f*i,0,area.z+.1f*j}).depth)
                    ridge.depth=std::max(-110,ridge.depth-cut/3);
                deposit(i,j,ridge);
            }
        }
    }
    Vec position(int tile,int index) const {
        if(tile<fineCount()) return {area.x+.1f*(tile%area.columns*side+index%side),0,
                                     area.z+.1f*(tile/area.columns*side+index/side)};
        auto& m=*area.map;
        int k=tile-fineCount(),w=surveyWidth();
        if(regional()) return {float(k%w*8-m.half-m.originX)+.1f*(index%side),0,
                               float(k/w*8-m.half-m.originZ)+.1f*(index/side)};
        return {float((k%w*side+index%side)*m.spacing()-m.half-m.originX),0,
                float((k/w*side+index/side)*m.spacing()-m.half-m.originZ)};
    }
    void advanceWeather(std::int64_t tick) {
        if(!weather.layout) return;
        auto& m=*weather.layout;
        auto target=std::int64_t(m.clock.elapsed(tick+environmentTicks)*Weather::perHour);
        if(weather.step>=target) return;
        // Keep runoff in chronological order. A mark only shrinks, so summing
        // each rounded loss is equivalent to applying every intermediate step.
        struct Loss {int cell; float snow; int mm;};
        std::vector<Loss> losses;
        losses.reserve(prints.size());
        for(auto& group:prints) losses.push_back({group.first,weather.cells[group.first].snow,0});
        while(weather.step<target) {
            weather.advance();
            for(auto& loss:losses) {
                auto snow=weather.cells[loss.cell].snow;
                auto delta=std::abs((snow-loss.snow)*m.snowRatio);
                loss.mm=snow<.01f ? 4000 : std::min(4000,loss.mm+int(std::round(std::min(4000.f,delta))));
                loss.snow=snow;
            }
        }
        for(auto loss:losses) if(loss.mm) {
            // record can erase the last index in this cell.
            auto group=prints.find(loss.cell);
            if(group==prints.end()) continue;
            auto& ids=group->second;
            for(auto it=ids.begin();it!=ids.end();) {
                auto id=*it++;
                bool last=it==ids.end();
                int k=int(id/(side*side)),i=int(id%(side*side));
                auto n=entry(k,i);
                int remaining=std::max(0,std::abs(n.snow)-loss.mm);
                n.snow=n.snow<0 ? -remaining : remaining;
                record(k,i,n);
                if(last) break;
            }
        }
    }
    // Sparse little-endian records, versioned against the authored layout.
    std::vector<std::uint8_t> saveHeader() const {
        std::vector<std::uint8_t> bytes;
        auto put=[&](unsigned v) { for(unsigned i=0;i<4;++i) bytes.push_back(std::uint8_t(v>>(8*i))); };
        if(weather.layout) {
            put(0x334c4f53);
            for(auto word:weather.snapshot()) put(word);
        }
        put(regional() ? 0x344c4f53u : area.map ? 0x324c4f53 : 0x314c4f53);
        if(area.map) {put(unsigned(area.map->revision)); put(unsigned(area.map->revision>>32));}
        put(area.x); put(area.z); put(area.columns); put(area.rows);
        for(auto type:area.surfaces) put(unsigned(type));
        put(revision);
        return bytes;
    }
    void saveTile(std::vector<std::uint8_t>& bytes,int k,const Tile& t) const {
        auto put=[&](unsigned v) { for(unsigned i=0;i<4;++i) bytes.push_back(std::uint8_t(v>>(8*i))); };
        for(auto& [i,n]:t.nodes) {
            if(regional()) {put(k); put(i);}
            else put(k*side*side+i);
            // The existing snow word has 19 unused bits, no larger save records.
            if(weather.layout) put(unsigned(n.snow+4000) | (n.lastPass<<13));
            put(unsigned(n.depth+110) | (unsigned(n.packing)<<10) | (unsigned(n.churn)<<20));
        }
    }
    std::vector<std::uint8_t> save() const {
        auto bytes=saveHeader();
        for(auto& [k,t]:tiles) saveTile(bytes,k,t);
        bytes.insert(bytes.end(),4,0xff);
        return bytes;
    }
    bool restore(std::span<const std::uint8_t> bytes) {
        std::size_t pos=0;
        auto get=[&] {
            unsigned v=0;
            for(unsigned i=0;i<4;++i) v|=unsigned(bytes[pos++])<<(8*i);
            return v;
        };
        Soil next;
        next.start(area);
        if(area.climate) {
            std::vector<std::uint32_t> words(next.weather.wordCount());
            if(bytes.size()<4+4*words.size() || get()!=0x334c4f53) return false;
            for(auto& v:words) v=get();
            if(!next.weather.restore(words)) return false;
        }
        if(bytes.size()-pos<(area.map ? 36 : 28)+area.surfaces.size()*4 ||
           get()!=(regional() ? 0x344c4f53u : area.map ? 0x324c4f53u : 0x314c4f53u) ||
           (area.map && (get()!=unsigned(area.map->revision) || get()!=unsigned(area.map->revision>>32))) ||
           get()!=unsigned(area.x) || get()!=unsigned(area.z) || get()!=unsigned(area.columns) ||
           get()!=unsigned(area.rows)) return false;
        for(auto type:area.surfaces) if(get()!=unsigned(type)) return false;
        unsigned version=get();
        if(version) next.revision=version-1;
        while(pos+4<=bytes.size()) {
            unsigned id=get();
            if(id==0xffffffffu) {
                if(pos!=bytes.size()) return false;
                std::vector<int>().swap(next.writing);
                next.revision=version;
                next.restoreEpoch=restoreEpoch+1;
                *this=std::move(next);
                return true;
            }
            if(!version || pos+4>bytes.size()) return false;
            unsigned tile=regional()?id:id/(side*side),offset=regional()?get():id%(side*side);
            if(tile>=unsigned(tileCount()) || offset>=side*side || pos+4>bytes.size()) return false;
            int k=int(tile),i=int(offset);
            int snow=0;
            unsigned pass=0;
            if(area.climate) {
                if(pos+8>bytes.size()) return false;
                unsigned v=get();
                pass=v>>13;
                v&=8191;
                if(v>8000 || (pass && (!regional() || pass>1+next.weather.step/Weather::perHour))) return false;
                snow=int(v)-4000;
            }
            unsigned raw=get();
            SoilNode n{int(raw&1023)-110,int((raw>>10)&1023),int(raw>>20),snow,pass};
            if(k<fineCount() && !interior(k%area.columns*side+i%side,k/area.columns*side+i/side)) return false;
            if(next.entry(k,i)!=SoilNode{} || n==SoilNode{} ||
               n.packing>1000 || n.churn>1000 || n.depth>910) return false;
            next.record(k,i,n);
        }
        return false;
    }
    void commit() {

        for(auto& p:pending) press(p);
        pending.clear();
        publish();
    }
};
struct Road {
    float grip,resistance;
    static Road footprint(const ContactPatch& p,const Soil* soil) {
        float pressure=p.pressure();
        auto road=sample(p.at,soil,pressure);
        if(!soil || !soil->area.map) return road;
        Vec f=infantry::unit({p.forward.x,0,p.forward.z}),r={f.z,0,-f.x};
        for(auto axis:{f*(.4f*p.length),r*(.4f*p.width)}) for(float side:{-1.f,1.f}) {
            auto edge=sample(p.at+axis*side,soil,pressure);
            road.grip+=edge.grip;
            road.resistance+=edge.resistance;
        }
        return {road.grip*.2f,road.resistance*.2f};
    }
    static Road sample(Vec p,const Soil* soil=nullptr,float pressure=0) {
        SoilNode n{};
        auto material=soil ? soil->profile(p,pressure,&n) : materials()[0];
        if(!soil || !material.depth) return {material.grip,material.drag};
        float sink=saturate(n.depth*.001f/material.depth);
        float support=n.support(material);
        float stress=pressure>0 ? pressure/(pressure+support) : 0.f;
        float cohesion=.00024f*n.packing*(1-material.moisture)-.00044f*n.churn*material.moisture;
        float grip=material.grip*(1+cohesion+(.75f-stress)*.32f);
        float drag=material.drag*(.55f+.55f*stress+1.6f*sink*material.moisture);
        return {grip,drag};
    }
};
}
