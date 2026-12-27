// Meridia, Jolt and both renderers share these seeded 64 m stand placements.
// The world survey supplies soil, water and alignments. Only derived geometry
// may be evicted. Nothing here reads the current camera or simulation clock.
#pragma once
#include "population.hpp"
#include "forest.hpp"
#include <deque>

namespace top::range::island {
struct StandCell {
    // Enclose every existing colour and sun test, including scaled saplings.
    float low=1e9f,high=-1e9f,pad{};
    std::vector<Tree> trees;
    std::vector<Landmark> solids;
};
struct Scatter {
    unsigned state;
    Scatter(int x,int z,unsigned stream) :
        state(scatter(assets().seed^scatter(unsigned(x))^scatter(unsigned(z)+stream))) {}
    float next() {state=1664525u*state+1013904223u; return float(state>>8)/16777216;}
};
inline const SessionAssets::Habitat* habitat(float x,float z,float margin) {
    auto& m=activeMap().plan.ground;
    if(!m.side || !m.contains(x,z)) return nullptr;
    x+=m.originX; z+=m.originZ;
    auto route=m.routes.at(x,z);
    if(route.column>=0) return nullptr;
    if(route.span>=0 && margin>0) {
        auto& section=m.routes.sections[m.routes.spans[route.span].section];
        float u=std::min(1.f,margin/section.blend);
        if(route.weight>1-u*u*(3-2*u)) return nullptr;
    }
    // Blueprints for clear strips are hard exclusions. Elsewhere select
    // one parent with bilinear probability, stable for each candidate.
    auto& primary=assets().habitats[m.habitat(x,z)];
    if(m.environment.empty() || primary.exclusion) return &primary;
    Scatter select(int(std::floor(x*8)),int(std::floor(z*8)),802);
    float u=select.next(),v=select.next();
    auto& selected=assets().habitats[m.habitats[m.blend(x,z).pick(u,v)]];
    return selected.exclusion ? &primary : &selected;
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
// Continuous patchiness with no stand boundary. Candidate and species
// choices use independent streams so renderer quality cannot move trunks.
inline float grove(float x,float z,float metres) {
    x/=metres; z/=metres;
    int i=int(std::floor(x)),j=int(std::floor(z));
    auto tap=[](int u,int v){return Scatter(u,v,4343).next();};
    return std::lerp(std::lerp(tap(i,j),tap(i+1,j),x-i),
                     std::lerp(tap(i,j+1),tap(i+1,j+1),x-i),z-j);
}
inline bool stem(int x,int z,Tree& t) {
    Scatter random(x,z,127);
    float a=x+1+random.next()*6,b=z+1+random.next()*6;
    auto rule=habitat(a,b,assets().clearing);
    if(!rule || !rule->trees) return false;
    float density=assets().density*rule->trees;
    float canopy=grove(a,b,43)*.7f+grove(a,b,15)*.3f;
    float stand=std::lerp(1.f,saturate((canopy-.24f)*3.1f)*1.35f,rule->cluster);
    // Increase stocking near a route before enforcing dry ground and clearance.
    if(rule->edgeGrowth>0) {
        auto& m=activeMap().plan.ground;
        auto route=m.routes.at(a+m.originX,b+m.originZ);
        density*=1+rule->edgeGrowth*route.weight;
    }
    if(random.next()>=density*stand) return false;
    Vec p{a,standHeight(a,b),b};
    if(!dry(p)) return false;
    float size=std::lerp(assets().minScale,assets().maxScale,random.next())*assets().scale*rule->scale;
    auto& mix=rule->mix[3]>0 ? rule->mix : assets().threshold;
    float chance=random.next();
    int species=0;
    while(species<3 && chance>=mix[species]) ++species;
    unsigned v=scatter(random.state);
    if(species<2 && v%assets().youngEvery==0) size*=assets().youngScale;
    t={p,size,random.next()*6.283185f,species,int(v%(species==2 ? 3 : species==3 ? 1 : 5))};
    return true;
}
// Far crowns are deterministic subsamples of the very same candidate grid.
// Cache a bounded number of 512 m blocks rather than millions of instances.
inline const std::vector<Tree>& crowns(int i,int j,int stride) {
    using Key=std::pair<std::uint64_t,std::array<int,3>>;
    thread_local std::map<Key,std::vector<Tree>> cache;
    thread_local std::deque<Key> fifo;
    const auto current=installed ? installed->revision : 0;
    Key key{current,{i,j,stride}};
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
        auto plant=[&](Tree tree){
            out.trees.push_back(tree);
            float margin=12*tree.scale;
            out.low=std::min(out.low,tree.root.y-margin);
            out.high=std::max(out.high,tree.root.y+margin+tree.scale*std::max(9.f,assets().heights[tree.species]*.5f));
            out.pad=std::max(out.pad,margin);
            float r=assets().radius[tree.species]*tree.scale,h=assets().heights[tree.species]*tree.scale;
            out.solids.push_back({{tree.root-Vec{r,.35f,r},tree.root+Vec{r,h,r}},Form::pine,0});
        };
        plant(t);
        Scatter young(x,z,182);
        auto h=habitat(t.root.x,t.root.z,0);
        if(t.species>=3 || !h || young.next()>=h->saplings) continue;
        float u=t.root.x+young.next()*7-3.5f,v=t.root.z+young.next()*7-3.5f;
        auto rule=habitat(u,v,assets().clearing);
        if(!rule || !rule->saplings || Landmarks::index(u)!=i || Landmarks::index(v)!=j ||
           std::hypot(u-t.root.x,v-t.root.z)<1.4f) continue;
        t.root={u,standHeight(u,v),v};
        t.scale*=.18f+.21f*young.next();
        t.angle+=2.f;
        if(dry(t.root)) plant(t);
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
        if(!log && rule->cluster>0 && random.next()>grove(x,z,18)+.36f) continue;
        float r=(.17f+random.next()*.83f)*(log ? 1.f : rule->stones);
        auto& map=activeMap();
        auto& m=map.plan.ground;
        if(!dry(p) && (log || p.y+map.roadLevel+.45f*r<m.level(x+m.originX,z+m.originZ))) continue;
        Vec half=log ? Vec{.14f,.14f,.63f+r} : Vec{r*.79f,r*.59f,r*.7f};
        if(log && random.next()<.5f) std::swap(half.x,half.z);
        out.solids.push_back({{p-half,p+half},log ? Form::timber : Form::rock,log ? 0x534637u : 0x676961u});
    }
    return out;
}
inline const StandCell& stand(int i,int j) {
    // Session resources are immutable for the session lifetime. Independent
    // bounded caches keep headless queries free of renderer locks.
    using Key=std::pair<std::uint64_t,Landmarks::Cell>;
    thread_local std::map<Key,StandCell> cache;
    thread_local std::deque<Key> fifo;
    const auto current=installed ? installed->revision : 0;
    Key k{current,{i,j}};
    if(auto it=cache.find(k);it!=cache.end()) return it->second;
    if(fifo.size()>=1024) {cache.erase(fifo.front()); fifo.pop_front();}
    fifo.push_back(k);
    return cache.emplace(k,grow(i,j)).first->second;
}
inline const std::vector<Landmark>& regionalSolids(int x,int z) {return stand(x,z).solids;}
}
