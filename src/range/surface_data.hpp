// renderer.hpp and vulkan_resources.hpp use this file to provide material layers and visibility calculations to both backends.
// It uses session_assets.hpp to hold the selected visual resources and starting object data.
#pragma once
#include "session_assets.hpp"
#include "frame.hpp"
#include "forest.hpp"
#include "meridia.hpp"
#include "card.hpp"
#include "inventory_sheet.hpp"
#include "smoke.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace top::range {
using Byte = unsigned char;

// Shared mesh, terrain atlas and sun projection for both renderers.
struct RenderStats {
    int calls{},trees{};
    unsigned landscapeTiles{},pendingTiles{};
    uint64_t landscapeBytes{},landscapeUpload{};
    uint64_t visibleMeshBytes{},queuedBytes{},cancelledJobs{},scratchBytes{},residentPages{};
    double oldestJobMs{};
    uint64_t triangles{};
    std::array<double,5> passes{};
    double gpuMs=-1,heapMiB=-1;
    void batch(int count,int instances=1) { ++calls; triangles+=uint64_t(count/3)*instances; }
};
struct SurfaceData {
    RenderStats counters;
    RenderStats totals() const {
        auto result=counters;
        for(auto& g:groups) result.trees+=g.visible;
        return result;
    }
    // Mip-major RGBA array. Colour and detail are paired for each material.
    static constexpr int treeLayers=14,treeSize=256,treeLevels=9;
    static std::vector<Byte> treePixels() {
        std::vector<Byte> result;
        std::array<std::ifstream,treeLayers> files;
        int index=0;
        for(auto name:{"bark","spruce","pine","crown0","crown1","crown2","crown3"}) for(auto type:{".rgba",".nrsm"}) {
            std::string path=assets().trees+name+type;
            auto& f=files[index++];
            f.open(path,std::ios::binary);
            if(!f) f.open("../"+path,std::ios::binary);
            if(!f) throw std::runtime_error("Missing "+path);
        }
        for(int size=treeSize;size;size/=2) for(auto& f:files) {
            auto start=result.size();
            int bytes=size*size*4;
            result.resize(start+bytes);
            if(!f.read(reinterpret_cast<char*>(result.data()+start),bytes))
                throw std::runtime_error("Incomplete tree mip chain");
        }
        return result;
    }
    struct Group {
        int first{},count{},visible{};
        std::array<int,2> casters{};
        int instances(int layer) const { return layer<0 ? visible : casters[layer]; }
        int offset(int layer) const { return layer<0 ? 0 : visible+(layer ? casters[0] : 0); }
        std::vector<ParticleSprite> placements;
    };
    Forest forest;
    std::array<Group,treeGroups> groups;
    using Stand=std::map<std::pair<int,int>,std::vector<unsigned>>;
    std::shared_ptr<const Stand> clusters;
    Forest canopy;
    Mesh prototypes(Forest source) {
        forest=std::move(source);
        auto index=std::make_shared<Stand>();
        for(unsigned i=0;i<forest->size();++i) {
            auto p=(*forest)[i].root;
            (*index)[{int(std::floor(p.x/64)),int(std::floor(p.z/64))}].push_back(i);
        }
        clusters=index;
        // Keep one actual crown per occupied group, preserving gaps and
        // species. The terrain and the physical trees are never merged.
        auto crowns=std::make_shared<std::vector<Tree>>();
        if(assets().canopyRange>400) {
            std::map<std::pair<int,int>,unsigned> tallest;
            for(unsigned i=0;i<forest->size();++i) {
                auto& t=(*forest)[i];
                auto key=std::pair{int(std::floor(t.root.x/assets().canopyGroup)),
                                   int(std::floor(t.root.z/assets().canopyGroup))};
                auto [it,added]=tallest.emplace(key,i);
                auto& prev=(*forest)[it->second];
                if(!added && t.scale*assets().heights[t.species]>prev.scale*assets().heights[prev.species])
                    it->second=i;
            }
            for(auto& [key,id]:tallest) crowns->push_back((*forest)[id]);
        }
        canopy=crowns;
        Mesh all;
        for(int i=0;i<treeGroups;++i) {
            int variant=i%variants;
            int species=groupSpecies(i);
            auto part=treeModel(species,i/variants,variant%5);
            groups[i].first=int(all.size());
            groups[i].count=int(part.size());
            all.insert(all.end(),part.begin(),part.end());
        }
        return all;
    }
    // Project the tree height relative to the full viewport height. Work in
    // squared units to avoid a square root per tree. Optics change the FOV.
    static int treeDetail(float distanceSquared,float height,float zoom) {
        float size=height*zoom/1.24f;
        float area=size*size;
        if(area>distanceSquared*.97f*.97f) return 0;
        if(area>distanceSquared*.48f*.48f) return 1;
        if(area>distanceSquared*.21f*.21f) return 2;
        return area>distanceSquared*.075f*.075f ? 3 : cardLevel;
    }
    // Keep card faces perpendicular to the line of sight. The atlas sector
    // preserves the original orientation of the model around its trunk.
    static ParticleSprite crown(const Tree& t,Vec d,float width=1) {
        float angle=std::atan2(d.x,-d.z);
        float sector=float(int(std::round((angle-t.angle)/.78539816f))&3);
        // From altitude a vertical quad would collapse to a line. Give
        // the top a small depth away from the observer, keeping the foot fixed.
        float tilt=.32f*std::clamp(-d.y/std::sqrt(std::max(.0001f,infantry::dot(d,d))),0.f,1.f);
        return {t.root,{t.scale,std::cos(angle),std::sin(angle)},{sector,width,tilt},{},{}};
    }
    struct Caster {int group; ParticleSprite pose;};
    std::array<std::vector<Caster>,2> shadowTrees;
    static bool inView(Vec d,Vec forward,Vec right,float tangent,float aspect,float radius) {
        float depth=infantry::dot(d,forward);
        auto inside=[&](Vec axis,float slope) {
            return std::abs(infantry::dot(d,axis))<=depth*slope+radius*std::sqrt(1+slope*slope);
        };
        return depth>=-radius && inside(right,tangent*aspect) && inside(infantry::cross(right,forward),tangent);
    }
    void place(Vec eye,Vec forward,Vec right,float aspect,Vec sun,float zoom=1) {
        auto maps=regions(eye,sun);
        Vec sx=infantry::unit(infantry::cross({0,1,0},sun)),sy=infantry::cross(sun,sx);
        for(auto& g:groups) g.placements.clear();
        for(auto& list:shadowTrees) list.clear();
        const auto& config=assets();
        float individual=std::min(config.canopyRange,400.f*zoom);
        // Shadows follow light-space coverage, never viewing direction or
        // scope magnification. Keep off-camera trees that project into a map.
        auto placeTree=[&](const Tree& t){
            Vec d=t.root-eye;
            float r=length2(d.x,d.z);
            if(r>individual*individual) return;
            int variant=t.species==3 ? 13 : t.species*5+t.variant;
            float height=t.scale*config.heights[t.species];
            Vec center=t.root+Vec{0,height*.5f,0};
            Vec delta=center-eye;
            // Measure to the central trunk segment. An observer beside a
            // tall tree should retain near detail when viewing its lower limbs.
            delta.y=std::max(0.f,std::abs(delta.y)-height*.35f);
            float range2=infantry::dot(delta,delta);
            auto model=[&](){return ParticleSprite{t.root,{t.scale,std::cos(t.angle),std::sin(t.angle)},{},{},{}};};
            if(inView(d+Vec{0,9*t.scale,0},forward,right,.62f,aspect,11*t.scale)) {
                float jitter=config.regional ? .88f+.24f*std::abs(std::sin(t.angle*3)) : 1.f;
                int level=treeDetail(range2,height*jitter,zoom);
                if(level==cardLevel) groups[cardStart+t.species].placements.push_back(crown(t,d));
                else groups[level*variants+variant].placements.push_back(model());
            }
            if(r>400.f*400.f) return; // Zoom must not extend the sun maps.
            float x=infantry::dot(center,sx),y=infantry::dot(center,sy);
            for(int i=0;i<2;++i) {
                auto& m=maps[i];
                if(std::abs(x-m[0])>m[2]+4.5f*t.scale || std::abs(y-m[1])>m[2]+11.f*t.scale) continue;
                int level=i ? 3 : (range2<height*height ? 1 : 2);
                if(range2>height*height*36)
                    shadowTrees[i].push_back({cardStart+t.species,crown(t,sun*-1.f)});
                else shadowTrees[i].push_back({level*variants+variant,model()});
            }
        };
        for(auto& [cell,indices]:*clusters) {
            float x=cell.first*64+32-eye.x,z=cell.second*64+32-eye.z;
            if(x*x+z*z>(individual+46)*(individual+46)) continue;
            for(auto index:indices) placeTree((*forest)[index]);
        }
        if(assets().regional) {
            individual=std::min(individual,768.f);
            int cx=Landmarks::index(eye.x),cz=Landmarks::index(eye.z);
            int n=int(std::ceil(individual/64))+1;
            for(int j=cz-n;j<=cz+n;++j) for(int i=cx-n;i<=cx+n;++i) {
                float x=i*64+32-eye.x,z=j*64+32-eye.z;
                if(x*x+z*z>(individual+46)*(individual+46)) continue;
                for(auto& tree:island::stand(i,j).trees) placeTree(tree);
            }
        }
        if(assets().regional) {
            float limit=std::min(assets().canopyRange,assets().landscapeRange>0 ? assets().landscapeRange : 100000.f);
            int cx=int(std::floor(eye.x/512)),cz=int(std::floor(eye.z/512));
            int n=int(std::ceil(limit/512))+1;
            auto& plan=island::activeMap().plan;
            for(int j=cz-n;j<=cz+n;++j) for(int i=cx-n;i<=cx+n;++i) {
                float x=i*512+256,z=j*512+256;
                if(!plan.ground.contains(x,z)) continue;
                float range=std::hypot(x-eye.x,z-eye.z);
                if(range>limit+363 || !inView({x-eye.x,-eye.y,z-eye.z},forward,right,.62f,aspect,600)) continue;
                // Split only blocks that straddle a distance band.
                for(int stride:{16,32,64}) {
                  float low=stride==16 ? 0.f : stride==32 ? 1550.f : 3700.f;
                  float high=stride==16 ? 1850.f : stride==32 ? 4300.f : limit;
                  if(range+363<low || range-363>high) continue;
                  for(auto& t:island::crowns(i,j,stride)) {
                    Vec d=t.root-eye;
                    float r=length2(d.x,d.z);
                    if(r<=individual*individual || r>limit*limit || !inView(d,forward,right,.62f,aspect,52)) continue;
                    float distance=std::sqrt(r);
                    float phase=island::grove(t.root.x,t.root.z,60);
                    if(stride!=(distance<1550+300*phase ? 16 : distance<3700+600*phase ? 32 : 64)) continue;
                    if(inView(d+Vec{0,9*t.scale,0},forward,right,.62f,aspect,11*t.scale))
                        groups[cardStart+t.species].placements.push_back(crown(t,d,stride/6.f));
                  }
                }
            }
        }
        for(auto& t:*canopy) {
            Vec d=t.root-eye;
            float r=length2(d.x,d.z);
            if(r<=individual*individual || r>assets().canopyRange*assets().canopyRange) continue;
            if(inView(d+Vec{0,9*t.scale,0},forward,right,.62f,aspect,11*t.scale))
                groups[cardStart+t.species].placements.push_back(crown(t,d,assets().canopyGroup/8.f));
        }
        // The two backends upload each group only once, in draw order.
        for(auto& g:groups) {
            g.visible=int(g.placements.size());
            g.casters={};
        }
        for(int i=0;i<2;++i) for(auto& caster:shadowTrees[i]) {
            auto& g=groups[caster.group];
            ++g.casters[i];
            g.placements.push_back(caster.pose);
        }
    }
    struct LitVertex { infantry::BodyVertex source; Vec normal; };
    std::vector<LitVertex> staging;
    template<class V>
    void prepare(std::span<const V> mesh) {
        if(mesh.size()%3) throw std::runtime_error("Incomplete surface triangle");
        staging.resize(mesh.size());
        for(std::size_t i=0;i<mesh.size();i+=3) {
            Vec a=mesh[i].pos;
            Vec n=infantry::cross(mesh[i+1].pos-a,mesh[i+2].pos-a);
            float squared=infantry::dot(n,n);
            n=squared>0 ? n*(1.f/std::sqrt(squared)) : Vec{0,1,0};
            for(auto j=i;j<i+3;++j) {
                auto& v=mesh[j];
                if constexpr(std::is_same_v<V,Vertex>)
                    staging[j]={{v.pos,v.colour,v.material,{}},n};
                else staging[j]={v,n};
            }
        }
    }
    static bool casts(island::PatchKey key,Vec at,int layer) {
        float size=key.width ? float(key.width) : float(island::edge);
        float range=(layer ? 256.f : 64.f)+size;
        return std::max(std::abs(key.x+size*.5f-at.x),std::abs(key.z+size*.5f-at.z))<=range;
    }
    static constexpr int resolution=1536;
    using Regions=std::array<std::array<float,4>,2>;
    static Regions regions(Vec at,Vec sun) {
        Vec sx=infantry::unit(infantry::cross({0,1,0},sun)),sy=infantry::cross(sun,sx);
        // Quantise the depth origin as well for distant regions. Camera motion shifts each map by
        // integral light-space texels only, independent of yaw and FOV.
        Regions maps{};
        for(int i=0;i<2;++i) {
            float radius=i ? 160.f : 24.f, step=2*radius/resolution;
            auto snap=[&](Vec axis){return step*std::round(infantry::dot(at,axis)/step);};
            maps[i]={snap(sx),snap(sy),radius,256*std::round(infantry::dot(at,sun)/256)};
        }
        return maps;
    }
    static constexpr int terrainLayers=12;
    static std::vector<Byte> terrainPixels() {
        std::ifstream file(assets().terrain,std::ios::binary);
        if(!file) file.open("../"+assets().terrain,std::ios::binary);
        std::vector<Byte> bytes(128*128*3*8);
        if(!file.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
            throw std::runtime_error("Missing or incomplete assets/terrain.rgb");
        // A 128-texel paint mask across a five-metre repeat. Both edges
        // meet on the line centre. Pad the row to fit the shared atlas.
        std::array<Byte,128*3> stripe{};
        constexpr Byte edge[]={255,112,24};
        for(int x=0;x<3;++x) for(int channel=0;channel<3;++channel)
            stripe[x*3+channel]=stripe[(127-x)*3+channel]=edge[x];
        bytes.reserve(terrainLayers*stripe.size()*128);
        for(int y=0;y<128;++y) bytes.insert(bytes.end(),stripe.begin(),stripe.end());
        // Proxy relief from existing CC0 photos. Wrap gradients before mip generation.
        for(int source:{0,5,4}) {
            auto sample=[&](int x,int y) {
                int i=((source*128+(y+128)%128)*128+(x+128)%128)*3;
                return (bytes[i]+2*bytes[i+1]+bytes[i+2])/4;
            };
            for(int y=0;y<128;++y) for(int x=0;x<128;++x) {
                int h=sample(x,y);
                int centre=source==0 ? 110 : source==5 ? 72 : 67;
                int sx=sample(x-1,y)-sample(x+1,y),sz=sample(x,y-1)-sample(x,y+1);
                bytes.push_back(Byte(std::clamp(128+sx,0,255)));
                bytes.push_back(Byte(std::clamp(128+sz,0,255)));
                bytes.push_back(Byte(std::clamp(128+3*(h-centre),0,255)));
            }
        }
        return bytes;
    }
};
} // namespace top::range
