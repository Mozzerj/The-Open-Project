// World 2 loads immutable formations here. Rendering and vehicle collision share
// the same convex prototypes. Character and sight queries clip against their
// planes directly so camera detail and residency cannot change gameplay.
#pragma once
#include "math.hpp"
#include <array>
#include <istream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace top::range {
struct RockShape {
    int tint{},texture{},count{};
    float repeat{},taper{};
    std::array<Vec,12> ring{};
    // Optional render-only scans. The authored convex envelope remains
    // authoritative for characters, vehicles and projectile queries.
    std::array<std::vector<Vec>,2> skin;
    template<class F> void triangles(bool coarse,F emit) const {
        int n=coarse ? 4 : count;
        auto low=[&](int i){return ring[i*count/n];};
        auto high=[&](int i){return low(i)*taper+Vec{0,1,0};};
        for(int i=0;i<n;++i) {
            int j=(i+1)%n;
            emit(low(i),high(i),high(j));
            emit(low(i),high(j),low(j));
            if(i && j) {
                emit(low(0),low(i),low(j));
                emit(high(0),high(j),high(i));
            }
        }
    }
};
struct RockBlock {
    Vec base;
    float c,s,rx,height,rz,shear,tilt;
    int shape;
    Vec point(Vec q) const {
        float u=q.x*rx,v=q.z*rz+q.y*shear;
        return base+Vec{c*u-s*v,q.y*height+tilt*q.x,s*u+c*v};
    }
    bool clip(const RockShape& form,Vec eye,Vec dir,float& enter,float& leave,float radius=0) const {
        auto local=[&](Vec d){
            float x=(d.x*c+d.z*s)/rx,y=(d.y-tilt*x)/height;
            return Vec{x,y,(d.z*c-d.x*s-shear*y)/rz};
        };
        Vec p=local(eye-base),v=local(dir);
        auto plane=[&](float a,float b){
            if(b==0) return a>=0;
            if(b>0) enter=std::max(enter,-a/b);
            else leave=std::min(leave,-a/b);
            return enter<=leave;
        };
        // Expand each world-space plane by the horizontal actor radius.
        // Under a sloping cap the vertical offset also depends on the dip.
        float cap=radius*std::abs(tilt)/(rx*height);
        if(!plane(p.y+cap,v.y) || !plane(1-p.y+cap,-v.y)) return false;
        Vec a=form.ring[form.count-1];
        for(int i=0;i<form.count;++i) {
            Vec b=form.ring[i];
            float x=a.z-b.z,z=b.x-a.x,k=a.x*b.z-a.z*b.x,y=k*(form.taper-1);
            float pad=0;
            if(radius>0) {
                float slope=(y-z*shear/rz)/height;
                pad=radius*std::sqrt(length2((x-slope*tilt)/rx,z/rz));
            }
            if(!plane(x*p.x+y*p.y+z*p.z+k+pad,x*v.x+y*v.y+z*v.z)) return false;
            a=b;
        }
        return true;
    }
};
struct RockField {
    static constexpr int capacity=16;
    float detail{},visibility{},shadow{};
    std::vector<RockShape> shapes;
    struct Cell {
        Vec centre{};
        float low=1e9f,high=-1e9f;
        std::vector<RockBlock> blocks;
    };
    std::vector<Cell> cells;
    std::unordered_map<unsigned long long,size_t> index;
    std::vector<RockBlock> pending;
    static auto key(int x,int z){return (static_cast<unsigned long long>(unsigned(x))<<32)|unsigned(z);}
    static int cell(float x){return int(std::floor(x/256));}
    static void require(bool ok){if(!ok) throw std::runtime_error("Invalid World 2 rock formation");}
    void read(std::string type,std::istream& row,int half) {
        if(type=="rock_lod") {
            require(row>>detail>>visibility>>shadow && detail>=visibility && detail<=1 &&
                    visibility>=0 && shadow>=0 && shadow<=1000);
        } else if(type=="rock_shape") {
            auto& f=shapes.emplace_back();
            require(shapes.size()<=capacity && row>>f.tint>>f.texture>>f.repeat>>f.taper>>f.count &&
                f.tint>=0 && f.tint<=0xffffff && f.texture>=0 && f.texture<8 &&
                f.repeat>=.1f && f.repeat<=100 && f.taper>=.2f && f.taper<=1 && f.count>=4 && f.count<=12);
            for(int i=0;i<f.count;++i) {
                auto& q=f.ring[i];
                require(row>>q.x>>q.z && std::abs(q.x)<=1 && std::abs(q.z)<=1);
            }
            for(int i=0;i<f.count;++i) {
                Vec a=f.ring[i],b=f.ring[(i+1)%f.count];
                require(a.x*b.z-a.z*b.x>.001f);
                for(int j=2;j<f.count;++j) {
                    Vec v=f.ring[(i+j)%f.count]-a;
                    require((b.x-a.x)*v.z-(b.z-a.z)*v.x>.001f);
                }
            }
        } else if(type=="rock_skin") {
            int level,n,k;
            require(!shapes.empty() && row>>level>>n>>k && level>=0 && level<2 &&
                    n>=3 && n<=7500 && k>=3 && k<=7500 && k%3==0);
            auto& mesh=shapes.back().skin[level];
            require(mesh.empty());
            std::vector<Vec> points(n);
            for(auto& p:points) require(row>>p.x>>p.y>>p.z && std::abs(p.x)<=1 &&
                                      p.y>=0 && p.y<=1 && std::abs(p.z)<=1);
            mesh.reserve(k);
            for(int i=0;i<k;++i) {
                int id;
                require(row>>id && id>=0 && id<n);
                mesh.push_back(points[id]);
            }
        } else {
            auto& b=pending.emplace_back();
            float angle;
            require(pending.size()<=250000 && row>>b.shape>>b.base.x>>b.base.z>>b.base.y
                >>b.rx>>b.height>>b.rz>>angle>>b.shear>>b.tilt && std::abs(b.tilt)<=12 && unsigned(b.shape)<shapes.size() &&
                std::abs(b.base.x)<=half && std::abs(b.base.z)<=half && std::abs(b.base.y)<100000 &&
                b.rx>=.1f && b.rx<=34 && b.height>=.1f && b.height<=32 && b.rz>=.1f && b.rz<=15 &&
                std::abs(angle)<=10 && std::abs(b.shear)<=4);
            b.c=std::cos(angle); b.s=std::sin(angle);
            b.rx*=.5f; b.rz*=.5f;
        }
        std::string tail;
        require(!(row>>tail));
    }
    void finish(Vec origin) {
        for(auto b:pending) {
            b.base=b.base-origin;
            int x=cell(b.base.x),z=cell(b.base.z);
            auto [it,added]=index.emplace(key(x,z),cells.size());
            if(added) cells.emplace_back();
            auto& c=cells[it->second];
            c.low=std::min(c.low,b.base.y-std::abs(b.tilt));
            c.high=std::max(c.high,b.base.y+b.height+std::abs(b.tilt));
            c.centre={x*256+128.f,(c.low+c.high)*.5f,z*256+128.f};
            c.blocks.push_back(b);
        }
        std::vector<RockBlock>().swap(pending);
    }
    template<class F> void visit(float x,float z,float endX,float endZ,F emit) const {
        for(int j=cell(z);j<=cell(endZ);++j) for(int i=cell(x);i<=cell(endX);++i) {
            auto it=index.find(key(i,j));
            if(it==index.end()) continue;
            for(auto& b:cells[it->second].blocks)
                if(b.base.x>=x && b.base.x<endX && b.base.z>=z && b.base.z<endZ) emit(b);
        }
    }
};
}
