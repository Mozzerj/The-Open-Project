// Presentation requests visible patches here for both backends and both lenses.
// The session's immutable survey supplies heights. Mutable soil remains in SoilView.
#pragma once
#include "meridia.hpp"
#include "mesh.hpp"
#include "shapes.hpp"
#include <bit>

namespace top::range::island {
struct PatchKey {
    int x,z,width;
    auto operator<=>(const PatchKey&) const=default;
};
inline constexpr unsigned patchSide=16,patchVertices=(patchSide*patchSide+4*patchSide)*6;
struct Patch {
    Mesh mesh;
    float error{},low=1e9f,high=-1e9f;
};
using Pages=std::map<PatchKey,std::shared_ptr<const Patch>>;

inline auto children(PatchKey p) {
    int w=p.width/2;
    return std::array<PatchKey,4>{{{p.x,p.z,w},{p.x+w,p.z,w},{p.x,p.z+w,w},{p.x+w,p.z+w,w}}};
}
// Only visual lattice samples go to disk. Physics always uses the source.
struct Lattice {
    float y[patchSide+1][patchSide+1]{};
    float error{};
};
inline Lattice samplePatch(PatchKey key) {
    Lattice grid;
    int step=key.width/patchSide;
    for(unsigned j=0;j<=patchSide;++j) for(unsigned i=0;i<=patchSide;++i) {
        int x=key.x+int(i)*step,z=key.z+int(j)*step;
        float h=grid.y[j][i]=localNode(x,z);
        if(step>2 && i && j) {
            float mid=localNode(x-step/2,z-step/2);
            grid.error=std::max(grid.error,std::abs(mid-(grid.y[j-1][i-1]+h)*.5f));
        }
    }
    return grid;
}
inline std::shared_ptr<const Patch> compilePatch(PatchKey key,const Lattice& grid) {
    auto page=std::make_shared<Patch>();
    page->error=grid.error;
    constexpr int n=patchSide;
    int step=key.width/n;
    Vec points[n+1][n+1];
    for(int j=0;j<=n;++j) for(int i=0;i<=n;++i) {
        float y=grid.y[j][i];
        points[j][i]={float(key.x+i*step),y,float(key.z+j*step)};
        page->low=std::min(page->low,y);
        page->high=std::max(page->high,y);
    }
    page->mesh.reserve((n*n+4*n)*6);
    auto quad=[&](Vec a,Vec b,Vec c,Vec d){
        for(auto v:{a,c,b,a,d,c}) page->mesh.push_back({v,{.88f,.91f,.92f},38});
    };
    for(int j=0;j<n;++j) for(int i=0;i<n;++i) {
        Vec a=points[j][i],c=points[j+1][i+1];
        quad(a,points[j][i+1],c,points[j+1][i]);
    }
    // Edge skirts cover differences while neighbours refine independently.
    auto skirt=[&](Vec a,Vec b){
        Vec down{0,std::max(2.f,2*page->error+step),0};
        quad(a,b,b-down,a-down);
    };
    for(int i=0;i<n;++i) {
        skirt(points[0][i],points[0][i+1]);
        skirt(points[n][i+1],points[n][i]);
        skirt(points[i+1][0],points[i][0]);
        skirt(points[i][n],points[i+1][n]);
    }
    return page;
}

class Landscape {
    using Job=std::shared_future<std::shared_ptr<const Patch>>;
    struct Entry { Job job; unsigned used; bool refined=false; };
    std::map<PatchKey,Entry> cache;
    std::vector<PatchKey> roots;
    Pages visible,structures;
    Vec previous{};
    bool moving{};
    unsigned tick{},pending{};
    size_t capacity{};
    Workers workers;
    // Carve out the pinned detailed sector before building the permanent
    // fallback. Roots cannot overlap the live road or its deformation.
    void seed(PatchKey p) {
        int endX=p.x+p.width,endZ=p.z+p.width;
        constexpr int r=koivu::radius;
        if(p.x>=-r && endX<=r && p.z>=-r && endZ<=r) return;
        if(p.x<r && endX>-r && p.z<r && endZ>-r) {
            for(auto child:children(p)) seed(child);
            return;
        }
        roots.push_back(p);
    }
    void warm(const Plan& plan) {
        // One disposable, versioned coarse cache per installation. The input
        // includes every world setting used by the forestry height generator.
        std::uint64_t version=plan.revision^0x54504c0000000001ull;
        for(float v:{resources.channel,resources.streamWidth,resources.roadStart,resources.bend,
                     resources.secondary,resources.extension,resources.ditch,resources.rut})
            version=(version^std::bit_cast<std::uint32_t>(v))*1099511628211ull;
        const char* path="build/landscape.cache";
        std::vector<Lattice> samples(roots.size());
        auto bytes=std::streamsize(samples.size()*sizeof(Lattice));
        auto data=reinterpret_cast<char*>(samples.data());
        auto checksum=[&]{
            auto h=version;
            for(std::streamsize i=0;i<bytes;++i) h=(h^static_cast<unsigned char>(data[i]))*1099511628211ull;
            return h;
        };
        std::ifstream in(path,std::ios::binary);
        std::uint64_t tag{};
        bool valid=in.read(reinterpret_cast<char*>(&tag),sizeof(tag)) && in.read(data,bytes) &&
                   in.peek()==EOF && tag==checksum();
        in.close();
        if(!valid) {
            std::vector<std::shared_future<Lattice>> jobs;
            for(auto p:roots) jobs.push_back(workers.submit([p]{return samplePatch(p);}));
            for(size_t i=0;i<roots.size();++i) samples[i]=jobs[i].get();
            tag=checksum();
            std::ofstream out(path,std::ios::binary);
            out.write(reinterpret_cast<const char*>(&tag),sizeof(tag)).write(data,bytes);
        }
        for(size_t i=0;i<roots.size();++i) {
            auto p=roots[i];
            cache.emplace(p,Entry{workers.submit([p,g=samples[i]]{return compilePatch(p,g);}),0});
        }
    }
public:
    Landscape() {
        // Group immutable authored structures only. Interactive and damaged
        // objects retain their own render and collision state.
        std::map<PatchKey,MeshBuilder> groups;
        for(auto b:resources.blocks) {
            PatchKey k{int(std::floor(b.x/edge))*edge,int(std::floor(b.z/edge))*edge,0};
            groups[k].box(b.x,b.y-b.h/2,b.z,b.w,b.h,b.d,b.colour);
        }
        for(auto& [key,group]:groups) {
            auto p=std::make_shared<Patch>();
            p->mesh=std::move(group.mesh);
            structures.emplace(key,p);
        }
        auto& plan=activeMap().plan;
        seed({-plan.half-plan.origin.x,-plan.half-plan.origin.z,2*plan.half});
        warm(plan);
        // Warm only the coarse cover during loading. Never wait inside a frame.
        for(auto p:roots) cache.at(p).job.get();
        capacity=std::min<size_t>(1200,roots.size()+size_t(resources.landscapeBudget)*1024*1024/(patchVertices*sizeof(Vertex)));
    }
    unsigned waiting() const { return pending; }
    const Pages& update(Vec eye,Vec forward,Vec right,float aspect,float focal,float distance,float pixels,float zoom=1.f) {
        visible.clear();
        ++tick;
        pending=0;
        Vec ahead=moving ? (eye-previous)*12 : Vec{};
        if(infantry::length(ahead)>256) ahead={};
        auto eyeX=Axis::split(eye.x),eyeZ=Axis::split(eye.z);
        previous=eye;
        moving=true;
        for(auto& [key,page]:structures) {
            float dx=eye.x-(key.x+edge/2),dz=eye.z-(key.z+edge/2);
            if(!distance || std::hypot(dx,dz)<=distance+2*edge) visible.emplace(key,page);
        }
        using Request=std::pair<float,PatchKey>;
        std::vector<Request> wanted;
        auto visit=[&](auto&& self,PatchKey p)->void {
            auto& item=cache.at(p);
            item.used=tick;
            auto patch=item.job.get();
            float half=p.width*.5f;
            Vec d{relative(Axis::split(p.x+half),eyeX),(patch->low+patch->high)*.5f-eye.y,
                  relative(Axis::split(p.z+half),eyeZ)};
            float radius=half*1.415f+(patch->high-patch->low)*.5f;
            float depth=infantry::dot(d,forward);
            float range=std::max(1.f,infantry::length(d)-radius);
            // Retain nearby off-camera casters. Refine just the lens footprint
            // when PiP shares the scene with a wider view.
            if((distance>0 && range>distance) || (range>256 && (depth < -radius ||
               std::abs(infantry::dot(d,right))>depth*.62f*aspect+radius*std::hypot(1.f,.62f*aspect) ||
               std::abs(infantry::dot(d,infantry::cross(right,forward)))>depth*.62f+radius*1.18f))) return;
            float lateral=std::hypot(infantry::dot(d,right),infantry::dot(d,infantry::cross(right,forward)));
            float lens=depth>0 && lateral<radius+depth*.62f*std::hypot(1.f,aspect)/zoom ? zoom : 1.f;
            float error=std::max(patch->error,p.width/256.f)*focal*lens/range;
            float priority=error*range/std::max(1.f,infantry::length(d-ahead)-radius);
            // Hysteresis prevents repeated switches around an LOD boundary.
            float threshold=item.refined ? .85f : 1.f;
            if(p.width>32 && (range*threshold<p.width || error>pixels*threshold)) {
                bool ready=true;
                for(auto k:children(p)) {
                    auto it=cache.find(k);
                    if(it==cache.end()) {
                        ready=false;
                        wanted.emplace_back(-priority,k);
                    } else {
                        it->second.used=tick;
                        if(it->second.job.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
                            ready=false;
                            ++pending;
                        }
                    }
                }
                if(ready) {
                    item.refined=true;
                    for(auto child:children(p)) self(self,child);
                    return;
                }
            }
            item.refined=false;
            visible.emplace(p,patch);
        };
        for(auto p:roots) visit(visit,p);
        std::sort(wanted.begin(),wanted.end());
        if(cache.size()+16>capacity) {
            for(auto i=cache.begin();i!=cache.end();) {
                if(i->second.used!=tick && i->second.job.wait_for(std::chrono::seconds(0))==std::future_status::ready)
                    i=cache.erase(i);
                else ++i;
            }
        }
        // Include jobs made obsolete by a turn in the submission budget.
        unsigned outstanding=0;
        for(auto& [key,item]:cache)
            if(item.job.wait_for(std::chrono::seconds(0))!=std::future_status::ready) ++outstanding;
        for(auto [priority,k]:wanted) {
            if(cache.size()>=capacity) break;
            if(outstanding>=16) { ++pending; continue; }
            ++outstanding;
            cache.emplace(k,Entry{workers.submit([k]{return compilePatch(k,samplePatch(k));}),tick});
            ++pending;
        }
        return visible;
    }
};
}
