// Meridia, Jolt and the renderer share these seeded 64 m stand placements.
// The world survey supplies soil, water and alignments. Only derived geometry
// may be evicted. Nothing here reads the current camera or simulation clock.
#pragma once
#include "population.hpp"
#include "forest.hpp"
#include <deque>

namespace top::range::island {
// Both visibility and rendering must include crowns rooted over the cell
// edge. Bound all cohorts, including roadside regrowth up to 0.42 scale.
inline float maximumStandScale(const SessionAssets& config) {
    float scale=0;
    for(auto& h:config.habitats)
        scale=std::max(scale,h.scale*std::max(.42f,config.maxScale*std::max({1.f,h.secondaryScale,config.youngScale})));
    return scale*config.scale;
}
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
inline const SessionAssets::Habitat* habitat(float x,float z,float margin,bool tree=false) {
    auto& m=activeMap().plan.ground;
    if(!m.side || !m.contains(x,z)) return nullptr;
    x+=m.originX; z+=m.originZ;
    auto route=m.routes.at(x,z);
    if(tree && route.span>=0 && m.routes.sections[m.routes.spans[route.span].section].trunks>=0) {
        auto& s=m.routes.sections[m.routes.spans[route.span].section];
        float edge=route.distance-s.width*.5f;
        if(edge<s.trunks || (s.ditch>0 && std::abs(edge-s.shoulder-2)<.55f)) return nullptr;
    } else if(route.column>=0) return nullptr;
    else if(route.span>=0 && margin>0) {
        auto& section=m.routes.sections[m.routes.spans[route.span].section];
        float u=std::min(1.f,margin/section.blend);
        if(route.weight>1-u*u*(3-2*u)) return nullptr;
    }
    // Blueprints for clear strips are hard exclusions. Elsewhere select
    // one parent with bilinear probability, stable for each candidate.
    auto& primary=assets().habitats[m.habitat(x,z)];
    // A zero stocking rate rules out trunks even if this habitat still
    // allows stones and litter. Keep those other transitions continuous.
    if(m.environment.empty() || primary.exclusion || (tree && !primary.trees)) return &primary;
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
// One continuous field across cell boundaries for mature trees, infill
// and roadside regrowth. Zero openings preserves the old distribution.
inline float stocking(float density,float openings) {
    if(openings<=0) return 1;
    return saturate((density-openings)*5.f);
}
inline bool stem(int x,int z,Tree& t) {
    Scatter random(x,z,127);
    float a=x+1+random.next()*6,b=z+1+random.next()*6;
    auto rule=habitat(a,b,assets().clearing,true);
    if(!rule || !rule->trees) return false;
    float density=assets().density*rule->trees;
    float local=grove(a,b,rule->groveMetres);
    float canopy=local*.7f+grove(a,b,15)*.3f;
    float stand=std::lerp(1.f,saturate((canopy-.24f)*3.1f)*1.35f,rule->cluster);
    // Increase stocking near a route before enforcing dry ground and clearance.
    if(rule->edgeGrowth>0) {
        auto& m=activeMap().plan.ground;
        auto route=m.routes.at(a+m.originX,b+m.originZ);
        density*=1+rule->edgeGrowth*route.weight;
    }
    if(random.next()>=density*stand*stocking(local,rule->openings)) return false;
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
// Query the final size. Close trees, distant crowns and all kinds of young
// growth must respect the same yard when crossing a stand boundary.
inline bool treeFits(const Tree& tree) {
    auto& map=activeMap();
    auto o=map.plan.origin;
    float r=std::max(assets().clearing,assets().radius[tree.species]*tree.scale);
    return !map.sites.cleared(tree.root.x+o.x,tree.root.z+o.z,r);
}
// Far crowns are deterministic subsamples of the very same candidate grid.
// Cache a bounded number of 512 m blocks rather than millions of instances.
// Measure the root range once, including relief and local terrain edits.
struct CrownBlock {
    std::vector<Tree> trees;
    float low{},high{},scale{};
    auto begin() const {return trees.begin();}
    auto end() const {return trees.end();}
};
inline const CrownBlock& crowns(int i,int j,int stride) {
    using Key=std::pair<std::uint64_t,std::array<int,3>>;
    thread_local std::map<Key,CrownBlock> cache;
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
        if(!stem(x+a,z+b,t) || !treeFits(t)) continue;
        if(result.trees.empty()) result.low=result.high=t.root.y;
        result.low=std::min(result.low,t.root.y);
        result.high=std::max(result.high,t.root.y);
        result.scale=std::max(result.scale,t.scale);
        result.trees.push_back(t);
    }
    return result;
}
inline StandCell grow(int i,int j) {
    StandCell out;
    auto plant=[&](Tree tree){
        if(!treeFits(tree)) return false;
        out.trees.push_back(tree);
        float margin=12*tree.scale;
        out.low=std::min(out.low,tree.root.y-margin);
        out.high=std::max(out.high,tree.root.y+margin+tree.scale*std::max(9.f,assets().heights[tree.species]*.5f));
        out.pad=std::max(out.pad,margin);
        float r=assets().radius[tree.species]*tree.scale,h=assets().heights[tree.species]*tree.scale;
        out.solids.push_back({{tree.root-Vec{r,.35f,r},tree.root+Vec{r,h,r}},Form::pine,0});
        return true;
    };
    for(int z=j*64;z<(j+1)*64;z+=8) for(int x=i*64;x<(i+1)*64;x+=8) {
        Tree t;
        if(!stem(x,z,t) || !plant(t)) continue;
        Scatter young(x,z,182);
        auto h=habitat(t.root.x,t.root.z,0);
        if(t.species>=3 || !h || young.next()>=h->saplings) continue;
        float u=t.root.x+young.next()*7-3.5f,v=t.root.z+young.next()*7-3.5f;
        auto rule=habitat(u,v,assets().clearing,true);
        if(!rule || !rule->trees || !rule->saplings || Landmarks::index(u)!=i || Landmarks::index(v)!=j ||
           std::hypot(u-t.root.x,v-t.root.z)<1.4f) continue;
        t.root={u,standHeight(u,v),v};
        t.scale*=.18f+.21f*young.next();
        t.angle+=2.f;
        if(dry(t.root)) plant(t);
    }
    // Younger stands use a separate seed. A one-metre inset on either
    // side of a cell boundary keeps roots apart even after cache eviction.
    auto& map=activeMap().plan.ground;
    auto space=[&](float x,float z,float gap) {
        for(auto& t:out.trees) {
            float a=x-t.root.x,b=z-t.root.z;
            if(a*a+b*b<gap*gap) return false;
        }
        return true;
    };
    if(assets().layered && assets().density>0) {
        float ceiling=0;
        for(auto& h:assets().habitats) ceiling=std::max(ceiling,h.infill*assets().density);
        for(int z=j*64;z<(j+1)*64;z+=4) for(int x=i*64;x<(i+1)*64;x+=4) {
            Scatter r(x,z,451);
            float a=x+1+2*r.next(),b=z+1+2*r.next();
            // Growth is bounded by one. Reject impossible candidates before
            // querying the survey or the road index, preserving the seed.
            float chance=r.next();
            if(chance>=ceiling) continue;
            auto* h=habitat(a,b,assets().clearing,true);
            if(!h || chance>=h->infill*assets().density || !h->trees) continue;
            float local=grove(a,b,h->groveMetres);
            float canopy=.7f*local+.3f*grove(a,b,15);
            float growth=std::lerp(1.f,saturate((canopy-.16f)*2.4f),h->cluster);
            if(chance>=h->infill*growth*assets().density*stocking(local,h->openings) || !space(a,b,2.f)) continue;
            Vec p{a,standHeight(a,b),b};
            if(!dry(p)) continue;
            auto& mix=h->mix[3]>0 ? h->mix : assets().threshold;
            float choice=r.next();
            int species=0;
            while(species<3 && choice>=mix[species]) ++species;
            float scale=h->secondaryScale*h->scale*assets().scale*
                        std::lerp(assets().minScale,assets().maxScale,r.next());
            plant({p,scale,r.next()*6.283185f,species,int(r.state%(species==2 ? 3 : species==3 ? 1 : 5))});
        }
    }
    // Roadside cohorts are owned by the same 64 m cells as the forest.
    // Restrict this denser search to cells intersecting an indexed corridor.
    auto& roads=map.routes;
    auto corridor=[&](){
        float x=i*64+map.originX,z=j*64+map.originZ;
        for(int b=RoadNetwork::cell(z);b<=RoadNetwork::cell(z+64-.01f);++b)
            for(int a=RoadNetwork::cell(x);a<=RoadNetwork::cell(x+64-.01f);++a)
                if(roads.buckets.contains(RoadNetwork::key(a,b))) return true;
        return false;
    };
    if(roads.hasMargins && assets().density>0 && corridor()) {
        for(int z=j*64;z<(j+1)*64;z+=2) for(int x=i*64;x<(i+1)*64;x+=2) {
            Scatter r(x,z,977);
            float a=x+.4f+1.2f*r.next(),b=z+.4f+1.2f*r.next();
            float u=a+map.originX,v=b+map.originZ;
            auto hit=roads.at(u,v);
            if(hit.span<0 || !map.contains(a,b)) continue;
            auto& s=roads.sections[roads.spans[hit.span].section];
            float d=hit.distance-.5f*s.width;
            if(!s.regrowth || d<s.young || d>s.strip || (s.ditch>0 && std::abs(d-s.shoulder-2)<.55f)) continue;
            auto& h=assets().habitats[map.habitat(u,v)];
            if(!h.trees || !h.saplings || r.next()>=s.regrowth*h.saplings*assets().density*stocking(grove(a,b,h.groveMetres),h.openings) || !space(a,b,1.f)) continue;
            Vec p{a,standHeight(a,b),b};
            if(!dry(p)) continue;
            auto& mix=h.mix[3]>0 ? h.mix : assets().threshold;
            float chance=r.next();
            int species=0;
            while(species<3 && chance>=mix[species]) ++species;
            float scale=(.10f+.32f*r.next())*h.scale*assets().scale;
            plant({p,scale,r.next()*6.283185f,species,int(r.state%(species==2 ? 3 : species==3 ? 1 : 5))});
        }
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
        if(map.sites.cleared(x+m.originX,z+m.originZ,std::max(half.x,half.z))) continue;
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
// A 64 m stand fits inside a 46 m radius. Loading and live placement
// must cover exactly the same cells, including diagonals at negative X/Z.
template<class Visit> inline void nearbyStands(Vec eye,float range,Visit visit) {
    int cx=Landmarks::index(eye.x),cz=Landmarks::index(eye.z);
    int n=int(std::ceil(range/64))+1;
    for(int j=cz-n;j<=cz+n;++j) for(int i=cx-n;i<=cx+n;++i) {
        float x=i*64+32-eye.x,z=j*64+32-eye.z;
        if(x*x+z*z<=(range+46)*(range+46)) visit(i,j,x,z);
    }
}
inline constexpr float nearStands=400.f;
inline void warmStands(Vec start) {
    nearbyStands(start,std::min(nearStands,assets().canopyRange),[](int i,int j,float,float){stand(i,j);});
}
inline const std::vector<Landmark>& regionalSolids(int x,int z) {return stand(x,z).solids;}
}
