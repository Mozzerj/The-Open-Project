// Meridia, Jolt and both renderers share these seeded 64 m stand placements.
// The world survey supplies soil, water and alignments. Only derived geometry
// may be evicted. Nothing here reads the current camera or simulation clock.
#pragma once
#include "population.hpp"
#include "forest.hpp"
#include <deque>

namespace top::range::island {
struct StandCell {
    std::vector<Tree> trees;
    std::vector<Landmark> solids;
};
struct Scatter {
    unsigned state;
    Scatter(int x,int z,unsigned stream) :
        state(scatter(resources.seed^scatter(unsigned(x))^scatter(unsigned(z)+stream))) {}
    float next() {state=1664525u*state+1013904223u; return float(state>>8)/16777216;}
};
inline const SessionAssets::Habitat* habitat(float x,float z,float margin) {
    auto& m=activeMap().plan.ground;
    if(!m.side || !m.contains(x,z)) return nullptr;
    if(activeMap().plan.forestry && std::max(std::abs(x),std::abs(z))<=koivu::radius &&
       (koivu::verge(x,z)<5+margin || koivu::bank(x,z)<4+margin)) return nullptr;
    x+=m.originX; z+=m.originZ;
    auto route=m.routes.at(x,z);
    if(route.column>=0) return nullptr;
    if(route.span>=0 && margin>0) {
        auto& section=m.routes.sections[m.routes.spans[route.span].section];
        float u=std::min(1.f,margin/section.blend);
        if(route.weight>1-u*u*(3-2*u)) return nullptr;
    }
    return &resources.habitats[m.habitat(x,z)];
}
inline float standHeight(float x,float z) {
    int i=int(std::floor(x/2))*2,j=int(std::floor(z/2))*2;
    float a=(x-i)/2,b=(z-j)/2;
    float l=localNode(i,j),r=localNode(i+2,j+2);
    return (a>=b ? l*(1-a)+localNode(i+2,j)*(a-b)+r*b :
                  l*(1-b)+localNode(i,j+2)*(b-a)+r*a);
}
inline bool dry(Vec p) {
    auto& m=activeMap().plan.ground;
    return p.y+activeMap().roadLevel>m.level(p.x+m.originX,p.z+m.originZ)+.05f;
}
inline bool stem(int x,int z,Tree& t) {
    Scatter random(x,z,127);
    float a=x+1+random.next()*6,b=z+1+random.next()*6;
    auto rule=habitat(a,b,resources.clearing);
    if(!rule || !rule->trees) return false;
    float density=resources.density*rule->trees;
    float stand=.76f+.48f*float(scatter(unsigned(x/40)^scatter(unsigned(z/40)))>>8)/16777216;
    if(random.next()>=density*stand) return false;
    Vec p{a,standHeight(a,b),b};
    if(!dry(p)) return false;
    float size=std::lerp(resources.minScale,resources.maxScale,random.next())*resources.scale*rule->scale;
    auto& mix=rule->mix[3]>0 ? rule->mix : resources.threshold;
    float chance=random.next();
    int species=0;
    while(species<3 && chance>=mix[species]) ++species;
    unsigned v=scatter(random.state);
    if(species<2 && v%resources.youngEvery==0) size*=resources.youngScale;
    t={p,size,random.next()*6.283185f,species,int(v%(species==2 ? 3 : species==3 ? 1 : 5))};
    return true;
}
// Far crowns are deterministic subsamples of the very same candidate grid.
// Cache a bounded number of 512 m blocks rather than millions of instances.
inline const std::vector<Tree>& crowns(int i,int j,int stride) {
    using Key=std::array<int,3>;
    thread_local std::map<Key,std::vector<Tree>> cache;
    thread_local std::deque<Key> fifo;
    Key key{i,j,stride};
    if(auto it=cache.find(key);it!=cache.end()) return it->second;
    if(fifo.size()>=2048) {cache.erase(fifo.front());fifo.pop_front();}
    fifo.push_back(key);
    auto& result=cache[key];
    for(int x=i*512;x<(i+1)*512;x+=stride) for(int z=j*512;z<(j+1)*512;z+=stride) {
        Scatter r(x,z,319);
        Tree t;
        int a=int(r.next()*(stride/8))*8,b=int(r.next()*(stride/8))*8;
        if(stem(x+a,z+b,t)) result.push_back(t);
    }
    return result;
}
inline StandCell grow(int i,int j) {
    StandCell out;
    for(int z=j*64;z<(j+1)*64;z+=8) for(int x=i*64;x<(i+1)*64;x+=8) {
        Tree t;
        if(!stem(x,z,t)) continue;
        out.trees.push_back(t);
        float r=resources.radius[t.species]*t.scale,h=resources.heights[t.species]*t.scale;
        out.solids.push_back({{t.root-Vec{r,.35f,r},t.root+Vec{r,h,r}},Form::pine,0});
    }
    // Independent streams keep undergrowth edits from moving solid trunks.
    Scatter random(i,j,731);
    for(int n=0;n<40;++n) {
        float x=i*64+1+62*random.next(),z=j*64+1+62*random.next();
        auto rule=habitat(x,z,1.3f);
        if(!rule) continue;
        bool log=n>=32;
        if(random.next()>=(log ? .16f*rule->wood : .19f*rule->rocks)) continue;
        Vec p{x,standHeight(x,z),z};
        if(!dry(p)) continue;
        float r=.17f+random.next()*.83f;
        Vec half=log ? Vec{.14f,.14f,.63f+r} : Vec{r*.79f,r*.59f,r*.7f};
        if(log && random.next()<.5f) std::swap(half.x,half.z);
        out.solids.push_back({{p-half,p+half},log ? Form::timber : Form::rock,log ? 0x534637u : 0x676961u});
    }
    return out;
}
inline const StandCell& stand(int i,int j) {
    // Session resources are immutable for the process lifetime. Independent
    // bounded caches keep headless queries free of renderer locks.
    using Key=Landmarks::Cell;
    thread_local std::map<Key,StandCell> cache;
    thread_local std::deque<Key> fifo;
    Key k{i,j};
    if(auto it=cache.find(k);it!=cache.end()) return it->second;
    if(fifo.size()>=1024) {cache.erase(fifo.front()); fifo.pop_front();}
    fifo.push_back(k);
    return cache.emplace(k,grow(i,j)).first->second;
}
inline const std::vector<Landmark>& regionalSolids(int x,int z) {return stand(x,z).solids;}
}
