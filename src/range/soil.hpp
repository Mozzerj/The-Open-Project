// Wheel and foot contacts update this ground state. The terrain renderer reads the resulting ruts.
// Material profiles set ground response. Sparse tiles allocate samples only where the ground changes.
#pragma once
#include "animation.hpp"
#include "soil_map.hpp"
#include <map>
#include <vector>
#include <span>

namespace top::range {
struct SoilArea {
    int x{},z{},columns{},rows{};
    std::vector<SurfaceType> surfaces;
    float (*height)(int,int){};
    SurfaceType (*classify)(float,float){};
    bool relief{};
    const SoilMap* map{}; // Owned by the immutable active Plan.
    bool enabled() const {return map || !surfaces.empty();}
    const SoilColumn* column(float a,float b) const {
        if(!map || contains(a,b) || !map->contains(a,b)) return nullptr;
        return &map->at(a+map->originX,b+map->originZ);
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
        std::array<SoilNode,side*side> nodes{};
        bool operator==(const Tile&) const = default;
    };
    struct Dirty {
        int x0=side,z0=side,x1=0,z1=0;
        unsigned revision{};
        bool operator==(const Dirty&) const = default;
    };
    SoilArea area;
    std::map<int,Tile> tiles;
    std::map<int,Dirty> changed;
    std::vector<ContactPatch> pending;
    unsigned revision{};
    bool operator==(const Soil& other) const {
        return area==other.area && tiles==other.tiles && revision==other.revision;
    }
    int key(int x,int z) const { return x/side+(z/side)*area.columns; }
    int index(int x,int z) const { return x%side+side*(z%side); }
    bool interior(int x,int z) const { return x>0 && z>0 && x<side*area.columns && z<side*area.rows; }
    SoilNode node(int x,int z) const {
        if(!interior(x,z)) return {};
        auto t=tiles.find(key(x,z));
        return t==tiles.end() ? SoilNode{} : t->second.nodes[index(x,z)];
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
    int fineCount() const {return area.columns*area.rows;}
    int surveyWidth() const {
        if(!area.map) return 0;
        int size=side*area.map->spacing();
        return (2*area.map->half+size-1)/size;
    }
    int tileCount() const {return fineCount()+surveyWidth()*surveyWidth();}
    std::pair<int,int> address(Vec p) const {
        auto& m=*area.map;
        auto axis=[&](float v){return std::clamp(int((v+m.half)/m.spacing()),0,2*m.half/m.spacing()-1);};
        int x=axis(p.x+m.originX),z=axis(p.z+m.originZ);
        return {fineCount()+x/side+surveyWidth()*(z/side),index(x,z)};
    }
    SoilNode entry(int tile,int offset) const {
        auto t=tiles.find(tile);
        return t==tiles.end() ? SoilNode{} : t->second.nodes[offset];
    }
    void record(int tile,int offset,SoilNode n) {
        if(tile<fineCount()) {
            write(tile%area.columns*side+offset%side,tile/area.columns*side+offset/side,n);
            return;
        }
        if(n==entry(tile,offset)) return;
        tiles[tile].nodes[offset]=n;
        auto& b=changed[tile];
        if(b.revision!=revision+1) b={};
        int x=offset%side,z=offset/side;
        b.x0=std::min(b.x0,x); b.x1=std::max(b.x1,x);
        b.z0=std::min(b.z0,z); b.z1=std::max(b.z1,z);
        b.revision=revision+1;
    }
    SoilNode sample(Vec p) const {
        if(area.column(p.x,p.z)) {
            auto [k,i]=address(p);
            return entry(k,i);
        }
        return node(int(std::round((p.x-area.x)*10)),int(std::round((p.z-area.z)*10)));
    }
    SoilProfile profile(Vec p,float pressure=0) const {
        if(auto c=area.column(p.x,p.z)) return c->resolve(.001f*sample(p).depth,pressure);
        return profiles[int(area.material(p.x,p.z))];
    }
    void submit(ContactPatch p) {
        if(p.newtons>0 && profile(p.at).depth>0) pending.push_back(p);
    }
    void write(int x,int z,SoilNode value) {
        if(!interior(x,z) || value==node(x,z)) return;
        tiles[key(x,z)].nodes[index(x,z)]=value;
        for(int dz=0;dz<=(z%side==0);++dz) for(int dx=0;dx<=(x%side==0);++dx) {
            int k=key(x-dx,z-dz);
            auto& b=changed[k];
            if(b.revision!=revision+1) b={};
            int i=x%side+dx*side,j=z%side+dz*side;
            b.x0=std::min(i,b.x0); b.x1=std::max(i,b.x1);
            b.z0=std::min(j,b.z0); b.z1=std::max(j,b.z1);
            b.revision=revision+1;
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
    void press(const ContactPatch& p) {
        if(auto c=area.column(p.at.x,p.at.z)) {
            auto [k,i]=address(p.at);
            auto n=entry(k,i);
            compress(n,c->resolve(.001f*n.depth,p.pressure()),p.pressure(),p.seconds,p.sliding);
            record(k,i,n);
            return;
        }
        Vec f=infantry::unit({p.forward.x,0,p.forward.z}),r={f.z,0,-f.x};
        float pressure=p.pressure();
        int cx=int(std::round((p.at.x-area.x)*10)),cz=int(std::round((p.at.z-area.z)*10));
        int radius=int(std::ceil(5*(p.length+p.width)))+1;
        for(int z=cz-radius;z<=cz+radius;++z) for(int x=cx-radius;x<=cx+radius;++x) {
            if(!interior(x,z)) continue;
            Vec at={area.x+x*.1f,0,area.z+z*.1f};
            auto soil=profile(at);
            if(!soil.depth) continue;
            Vec d=at-p.at;
            float u=infantry::dot(d,r),v=infantry::dot(d,f);
            float coverage=saturate((.5f*p.width+.055f-std::abs(u))*10)*
                           saturate((.5f*p.length+.055f-std::abs(v))*10);
            if(!coverage) continue;
            auto n=node(x,z);
            int cut=compress(n,soil,pressure,coverage*p.seconds,p.sliding);
            write(x,z,n);
            // Part of the displaced volume forms a shoulder. The rest compacts.
            if(cut>=3) {
                float offset=(u<0 ? -1.f : 1.f)*(.5f*p.width+.11f)-u;
                int i=x+int(std::round(r.x*offset*10)),j=z+int(std::round(r.z*offset*10));
                if(!profile({area.x+.1f*i,0,area.z+.1f*j}).depth) continue;
                auto ridge=node(i,j);
                ridge.depth=std::max(-110,ridge.depth-cut/3);
                write(i,j,ridge);
            }
        }
    }
    // Sparse little-endian records, versioned against the authored layout.
    std::vector<std::uint8_t> save() const {
        std::vector<std::uint8_t> bytes;
        auto put=[&](unsigned v) { for(unsigned i=0;i<4;++i) bytes.push_back(std::uint8_t(v>>(8*i))); };
        put(area.map ? 0x324c4f53 : 0x314c4f53);
        if(area.map) {put(unsigned(area.map->revision)); put(unsigned(area.map->revision>>32));}
        put(area.x); put(area.z); put(area.columns); put(area.rows);
        for(auto type:area.surfaces) put(unsigned(type));
        put(revision);
        for(auto& [k,t]:tiles) for(int i=0;i<side*side;++i) {
            auto n=t.nodes[i];
            if(n==SoilNode{}) continue;
            put(k*side*side+i);
            put(unsigned(n.depth+110) | (unsigned(n.packing)<<10) | (unsigned(n.churn)<<20));
        }
        put(0xffffffffu);
        return bytes;
    }
    bool restore(std::span<const std::uint8_t> bytes) {
        std::size_t pos=0;
        auto get=[&] {
            unsigned v=0;
            for(unsigned i=0;i<4;++i) v|=unsigned(bytes[pos++])<<(8*i);
            return v;
        };
        if(bytes.size()<(area.map ? 36 : 28)+area.surfaces.size()*4 ||
           get()!=(area.map ? 0x324c4f53u : 0x314c4f53u) ||
           (area.map && (get()!=unsigned(area.map->revision) || get()!=unsigned(area.map->revision>>32))) ||
           get()!=unsigned(area.x) || get()!=unsigned(area.z) || get()!=unsigned(area.columns) ||
           get()!=unsigned(area.rows)) return false;
        for(auto type:area.surfaces) if(get()!=unsigned(type)) return false;
        Soil next;
        next.area=area;
        unsigned version=get();
        if(version) next.revision=version-1;
        while(pos+4<=bytes.size()) {
            unsigned id=get();
            if(id==0xffffffffu) {
                if(pos!=bytes.size()) return false;
                next.revision=version;
                *this=std::move(next);
                return true;
            }
            if(!version || pos+4>bytes.size() || id/(side*side)>=unsigned(tileCount())) return false;
            int k=int(id/(side*side)),i=int(id%(side*side));
            unsigned raw=get();
            SoilNode n{int(raw&1023)-110,int((raw>>10)&1023),int(raw>>20)};
            if(k<fineCount() && !interior(k%area.columns*side+i%side,k/area.columns*side+i/side)) return false;
            if(next.entry(k,i)!=SoilNode{} || n==SoilNode{} ||
               n.packing>1000 || n.churn>1000 || n.depth>910) return false;
            next.record(k,i,n);
        }
        return false;
    }
    void commit() {
        if(pending.empty()) return;
        for(auto& p:pending) press(p);
        pending.clear();
        for(auto& [k,b]:changed) if(b.revision>revision) { ++revision; break; }
    }
};
struct Road {
    float grip,resistance;
    static Road sample(Vec p,const Soil* soil=nullptr,float pressure=0) {
        auto material=soil ? soil->profile(p,pressure) : profiles[0];
        if(!soil || !material.depth) return {material.grip,material.drag};
        auto n=soil->sample(p);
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
