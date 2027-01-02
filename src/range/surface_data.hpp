// vulkan_resources.hpp uses these material layers and visibility calculations to prepare scene resources.
// It uses session_assets.hpp to hold the selected visual resources and starting object data.
#pragma once
#include "session_assets.hpp"
#include "frame.hpp"
#include "model_texture.hpp"
#include "../content/pose.hpp"
#include "forest.hpp"
#include "meridia.hpp"
#include "card.hpp"
#include "inventory_sheet.hpp"
#include "smoke.hpp"
#include <array>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <optional>
#include "profile.hpp"
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace top::range {
using Byte = unsigned char;

// Shared mesh, terrain atlas and sun projection for all views.
struct RenderStats {
    int calls{},trees{};
    unsigned landscapeTiles{},pendingTiles{},capacityDeferred{};
    uint64_t landscapeBytes{},landscapeUpload{};
    uint64_t visibleMeshBytes{},queuedBytes{},cancelledJobs{},scratchBytes{},residentPages{};
    double oldestJobMs{};
    uint64_t triangles{};
    std::array<uint64_t,4> pageTriangles{};
    uint64_t clumpTriangles{},instanceBytes{};
    double treesMs{},coverMs{};
    // Ground and plants for each colour view. Optional capture probes only.
    std::array<double,4> worldMs{};
    // Depth copy, weather and local smoke for the primary and PiP views.
    // Zero denotes skipped work. Missing views and unavailable timings use -1.
    std::array<double,6> volumeMs{-1,-1,-1,-1,-1,-1};
    std::array<uint64_t,8> invocations{};
    // Submission to first shadow, near, far, world (both views), local, finish.
    std::array<double,6> passes{};
    double gpuMs=-1,heapMiB=-1;
    void batch(int count,int instances=1) { ++calls; triangles+=uint64_t(count/3)*instances; }
};
struct SurfaceData {
    // Mark category boundaries in a diagnostic pass without counting individual
    // draws twice or requesting any extra device queries.
    struct ShadowTally {
        const RenderStats& stats;
        int calls=stats.calls;
        uint64_t triangles=stats.triangles;
        void mark(FrameWork::Work& out) {
            if(!profiling) return;
            out.calls+=stats.calls-calls;
            out.triangles+=stats.triangles-triangles;
            calls=stats.calls;
            triangles=stats.triangles;
        }
    };
    // Only the legacy shed mesh carries the ceiling fixture material.
    // A floor or a mod map without those fixtures must stay unlit.
    static bool hasShedLamps(const Mesh& mesh) {
        return std::any_of(mesh.begin(),mesh.end(),[](const Vertex& v){return v.material==7;});
    }
    // Only static, unoccluded sky rays can reuse alternate half-resolution
    // samples. Each renderer owns its own history, never a previous optic.
    struct SkyHistory {
        Vec eye{},look{},right{},sun{},moon{};
        float zoom{},light{},density{};
        std::int64_t tick{};
        int width{},height{};
        bool valid{},odd{};
        float update(const RenderFrame& f,int w,int h,Vec air) {
            if(!assets().volume.enabled) { valid=false; return 0; }
            const auto& p=f.player;
            auto now=f.animationTick+(f.marks ? f.marks->environmentTicks : 0);
            bool eligible=!p.observing && !f.lamps.count && f.fx.lights.empty() &&
                          !f.gun.flash && assets().volume.clouds();
            auto solar=f.lighting.sunlight();
            auto& m=f.lighting.moon;
            float speed=infantry::length(assets().wind)*assets().volume.drift;
            bool reuse=eligible && valid && w==width && h==height && zoom==p.viewScale() &&
                eye==p.renderEye() && look==p.gaze() && right==p.earAxis() &&
                now>=tick && now-tick<=8 && (now-tick)*.01f*speed<.5f &&
                infantry::length(solar-sun)<.001f && infantry::length(m.direction-moon)<.001f &&
                std::abs(m.light-light)<.001f && std::abs(density-air.x)<1.e-7f;
            *this={p.renderEye(),p.gaze(),p.earAxis(),solar,m.direction,p.viewScale(),
                   m.light,air.x,now,w,h,eligible,!odd};
            return reuse ? (odd ? 2.f : 3.f) : 1.f;
        }
    } skyHistory;

    RenderStats counters;
    // Four world-anchored sky visibility probes. Only static scenery
    // enters these lobes. No extra camera, characters or network visibility.
    struct SkyProbe { int x{},z{}; bool valid{}; std::array<float,32> horizon{}; };
    std::array<SkyProbe,4> probes{};
    // Sample the two broadest octaves of sky() once. The cloud pattern
    // is world-fixed. Sun, overcast and roughness remain live in the shader.
    using ReflectionStrip=std::array<float,32*4>;
    static ReflectionStrip cloudStrip() {
        ReflectionStrip strip{};
        auto fract=[](float t){return t-std::floor(t);};
        auto hash=[&](float x,float y){
            float a=fract(.1031f*x),b=fract(.1031f*y);
            float d=a*(b+33.33f)+b*(a+33.33f)+a*(a+33.33f);
            return fract((a+b+2*d)*(a+d));
        };
        auto noise=[&](float x,float y){
            float i=std::floor(x),j=std::floor(y),u=x-i,v=y-j;
            u=u*u*(3-2*u); v=v*v*(3-2*v);
            return std::lerp(std::lerp(hash(i,j),hash(i+1,j),u),
                             std::lerp(hash(i,j+1),hash(i+1,j+1),u),v);
        };
        for(int k=0;k<32;++k) {
            float z=1-std::abs(1-(k%16)/8.f),x=1-z;
            if(k>8 && k<24) x=-x;
            if(k>16) z=-z;
            for(int band=0;band<2;++band) {
                float h=band ? .63f : .17f;
                float s=3.5f*std::sqrt((1-h*h)/(x*x+z*z))/(h+.12f);
                strip[4*k+2+band]=.54f*noise(s*x,s*z)+.27f*noise(2.03f*s*x,2.03f*s*z)+.095f;
            }
        }
        return strip;
    }
    ReflectionStrip reflectedCanopy(const RenderFrame& frame) {
        static const auto cloud=cloudStrip();
        auto result=cloud;
        if(!assets().regional || !frame.scenery || !assets().wetLook.z) return result;
        auto eye=frame.player.camera();
        float u=eye.x/24,v=eye.z/24;
        int i=int(std::floor(u)),j=int(std::floor(v));
        for(int b=j;b<=j+1;++b) for(int a=i;a<=i+1;++a) {
            auto& probe=probes[(a&1)+2*(b&1)];
            if(!probe.valid || probe.x!=a || probe.z!=b) {
                probe={a,b,true,{}};
                float x=24.f*a,z=24.f*b;
                if(!island::activeMap().plan.ground.contains(x,z)) continue;
                float base=island::standHeight(x,z);
                // Match the shader's diamond projection. Use the same
                // static placements as the world, never live units.
                auto occlude=[&](Vec p,float top,float radius) {
                    float dx=p.x-x,dz=p.z-z,r=dx*dx+dz*dz;
                    if(r<1 || r>1600 || top<=base) return;
                    float direction=8*std::abs(dz)/(std::abs(dx)+std::abs(dz));
                    if(dx<0) direction=16-direction;
                    if(dz<0) direction=32-direction;
                    int sector=int(direction+.5f);
                    float h=top-base, elevation=h/std::sqrt(h*h+r);
                    int spread=std::min(8,int(5*radius/std::sqrt(r)));
                    for(int n=-spread;n<=spread;++n) {
                        auto& edge=probe.horizon[(sector+n)&31];
                        edge=std::max(edge,elevation);
                    }
                };
                auto& map=island::activeMap();
                for(int n=0;n<16;++n) {
                    float angle=n*.39269908f;
                    float tx=x+39*std::cos(angle),tz=z+39*std::sin(angle);
                    if(map.plan.ground.contains(tx,tz))
                        occlude({tx,0,tz},island::standHeight(tx,tz),8);
                }
                for(int y=Landmarks::index(z-40);y<=Landmarks::index(z+40);++y)
                    for(int k=Landmarks::index(x-40);k<=Landmarks::index(x+40);++k)
                        for(auto& t:island::stand(k,y).trees)
                            occlude(t.root,t.root.y+t.scale*assets().heights[t.species],t.scale);
                map.landmarks.visit(x-40,z-40,x+40,z+40,[&](const Landmark& item){
                    if(!item.solid() || item.form==Form::pine || item.form==Form::broad) return;
                    Vec extent=item.bounds.hi-item.bounds.lo;
                    occlude(item.centre(),item.bounds.hi.y,.5f*std::max(extent.x,extent.z));
                });
            }
            float weight=(1-std::abs(u-a))*(1-std::abs(v-b));
            for(int n=0;n<32;++n) result[n*4]+=weight*probe.horizon[n];
        }
        // A wider angular filter for rough mud, sharing all four probes.
        for(int k=0;k<32;++k)
            result[4*k+1]=.5f*result[4*k]+.25f*(result[4*((k+31)&31)]+result[4*((k+1)&31)]);
        return result;
    }
    RenderStats totals() const {
        auto result=counters;
        for(int i=0;i<treeGroups;++i) result.trees+=groups[i].visible;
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
        dressBirch(result.data(),treeLayers,assets().broadleaf);
        return result;
    }
    // Three full precision vectors. Keep crown tilt and atlas sector exact.
    struct Plant {
        Vec point,variation,velocity;
        bool operator==(const Plant&) const=default;
    };
    static_assert(sizeof(Plant)==36);
    struct Group {
        int first{},count{},visible{};
        float radius{},low{},high{};
        std::array<int,2> casters{};
        // The two colour views and both sun cascades share one upload.
        std::vector<Plant> lens;
        int instances(int layer) const { return layer==-2 ? int(lens.size()) : layer<0 ? visible : casters[layer]; }
        int offset(int layer) const {
            if(layer==-2) return visible+casters[0]+casters[1];
            return layer<0 ? 0 : visible+(layer ? casters[0] : 0);
        }
        std::vector<Plant> placements;
    };
    // Vulkan can keep compact, view-independent far crown records.
    // Use CPU projection and culling when indirect crowns are unavailable.
    struct Root { Vec point; float scale,angle,width; };
    static_assert(sizeof(Root)==24);
    bool indirectCrowns{};
    unsigned diagnosticCrowns{},diagnosticLens{};
    std::array<std::vector<Root>,treeGroups-cardStart> farRoots;
    Forest forest;
    static constexpr int rockStart=treeGroups+island::groundForms;
    static constexpr int instanceGroups=rockStart+2*RockField::capacity;
    std::shared_ptr<const RockField> rocks;
    std::array<Group,instanceGroups> groups;
    using Stand=std::map<std::pair<int,int>,std::vector<unsigned>>;
    std::shared_ptr<const Stand> clusters;
    Forest canopy;
    Mesh prototypes(Forest source) {
        probes={};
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
            auto part=treeModel(species,i/variants,variant%5,assets().broadleaf);
            // Measure the actual prototype once. Rotation leaves its vertical
            // extent and distance from the trunk unchanged.
            auto& g=groups[i];
            for(auto& v:part) {
                g.radius=std::max(g.radius,std::hypot(v.pos.x,v.pos.z));
                g.low=std::min(g.low,v.pos.y);
                g.high=std::max(g.high,v.pos.y);
            }
            groups[i].first=int(all.size());
            groups[i].count=int(part.size());
            all.insert(all.end(),part.begin(),part.end());
        }
        if(assets().regional) for(int i=0;i<island::groundForms;++i) {
            auto part=island::clumpModel(i);
            auto& g=groups[treeGroups+i];
            for(auto& v:part) g.radius=std::max(g.radius,infantry::length(v.pos));
            if(i<=island::frond) g.radius+=Lighting::maxGrassBend;
            if(i==island::shortTuft) {
                auto& full=groups[treeGroups+island::tuft];
                full.radius=std::max(full.radius,g.radius);
            }
            g.first=int(all.size());
            g.count=int(part.size());
            all.insert(all.end(),part.begin(),part.end());
        }
        rocks=installed && installed->survey ? installed->survey->plan.ground.rocks : nullptr;
        if(rocks) for(int i=0;i<int(rocks->shapes.size());++i) {
            const auto& form=rocks->shapes[i];
            float material=51+form.texture+(4+std::log2(form.repeat))/12;
            for(int level=0;level<2;++level) {
                auto& g=groups[rockStart+2*i+level];
                g.first=int(all.size());
                if(!form.skin[level].empty()) {
                    for(auto q:form.skin[level]) all.push_back({q,rgb(form.tint),material});
                } else form.triangles(level!=0,[&](Vec a,Vec b,Vec c){
                    for(auto q:{a,b,c}) all.push_back({q,rgb(form.tint),material});
                });
                g.count=int(all.size())-g.first;
            }
        }
        return all;
    }
    // Project the tree height relative to the full viewport height. Work in
    // squared units to avoid a square root per tree. Optics change the FOV.
    static int treeDetail(float distanceSquared,float height,float zoom,bool regional=false,float* fade=nullptr) {
        float size=height*zoom/1.24f;
        float area=size*size;
        if(fade) *fade=0;
        if(area>distanceSquared*.97f*.97f) return 0;
        float nearSplit=regional ? .65f : .48f;
        if(area>distanceSquared*nearSplit*nearSplit) return 1;
        // In the last 8% of each branch range, allow the cheaper neighbour
        // to take over. Neither the detailed nor the shadow range grows.
        for(int level:{2,3}) {
            float split=level==2 ? (regional ? .37f : .21f) : (regional ? .165f : .075f);
            float limit=distanceSquared*split*split;
            if(area<=limit) continue;
            constexpr float start=.92f*.92f;
            if(fade && limit>area*start) *fade=std::clamp((limit/area-start)/(1-start),0.f,1.f);
            return level;
        }
        return cardLevel;
    }
    // Keep card faces perpendicular to the line of sight. The atlas sector
    // preserves the original orientation of the model around its trunk.
    static Plant crown(const Tree& t,Vec d,float width=1) {
        float angle=std::atan2(d.x,-d.z);
        float sector=float(int(std::round((angle-t.angle)/.78539816f))&3);
        // From altitude a vertical quad would collapse to a line. Give
        // the top a small depth away from the observer, keeping the foot fixed.
        float tilt=.32f*std::clamp(-d.y/std::sqrt(std::max(.0001f,infantry::dot(d,d))),0.f,1.f);
        return {t.root,{t.scale,std::cos(angle),std::sin(angle)},{sector,width,tilt}};
    }
    struct Caster {int group; Plant pose;};
    std::array<std::vector<Caster>,2> shadowTrees;
    static bool inView(Vec d,Vec forward,Vec right,float tangent,float aspect,float radius) {
        float depth=infantry::dot(d,forward);
        auto inside=[&](Vec axis,float slope) {
            return std::abs(infantry::dot(d,axis))<=depth*slope+radius*std::sqrt(1+slope*slope);
        };
        return depth>=-radius && inside(right,tangent*aspect) && inside(infantry::cross(right,forward),tangent);
    }
    // A card spans x = ±4 widths and y = −.5 to 19.98. About y = 9
    // the vertical and leafy tilt offsets are both under 11. At most
    // .66 of the half-width follows that tilt, so 4w + 14 encloses
    // sqrt((4w)^2 + 2*11^2 + 2*.66*4w*11) for w >= 1. See crowns.comp.
    static float crownRadius(float width) {return 4*std::max(1.f,width)+14;}
    // Placement and Vulkan use the same contiguous layers. The moon
    // only needs the near layer. An overlapping flare borrows the other.
    static int shadowLayers(const Lighting& sky,Vec primary) {
        if(primary.y<=0) return 0;
        return sky.lunarShadows() && !sky.sharedShadows() ? 1 : 2;
    }
    struct View {
        Vec eye,forward,right,sun;
        float aspect,zoom;
        bool pip;
        float surround=1;
        Vec flare{}; // During overlap each light has its own near projection.
        int layers=sun.y>0 ? 2 : 0;
        int contactLayers() const {return flare.y>0 ? 2 : layers ? 1 : 0;}
        // Weapon and focus zoom keep a rectangular viewport. Only the
        // rangefinder has a circular mask, with a separate PiP surround.
        bool fullLens() const {return !pip && zoom>1;}
        float lensSlope() const {return .62f/zoom*std::min(1.f,aspect)*(pip ? .81f : 1.f);}
        float mainZoom() const {return fullLens() ? zoom : surround;}
        float mainSlope() const {return fullLens() ? lensSlope() : .62f/surround;}
        float mainAspect() const {return fullLens() ? 1.f : aspect;}
        // A cold stand has no height bounds yet. Intersect the possible
        // heights of its footprint with all four frustum planes. Dry roots
        // can lie anywhere above sea level, including on high plateaux.
        bool column(float x,float z,float half,float bottom,float slope,float ratio) const {
            Vec up=infantry::cross(right,forward),u=forward*(slope*ratio),v=forward*slope;
            float lo=bottom-eye.y,hi=std::numeric_limits<float>::max();
            for(Vec n:{u+right,u-right,v+up,v-up}) {
                float d=n.x*x+n.z*z+(std::abs(n.x)+std::abs(n.z))*half;
                if(n.y>0) lo=std::max(lo,-d/n.y);
                else if(n.y<0) hi=std::min(hi,-d/n.y);
                else if(d<0) return false;
                if(lo>hi) return false;
            }
            return true;
        }
        bool operator==(const View&) const=default;
    };
    float lensTreeRange2{}; // The Vulkan crown pass shares the CPU lens cutover.
    void place(Vec eye,Vec forward,Vec right,float aspect,Vec sun,float zoom=1,bool pip=false,float surround=1) {
        place(View{eye,forward,right,sun,aspect,zoom,pip,surround},false);
    }
    void place(const View& view,bool shadowsOnly) {
        const auto& [eye,forward,right,sun,aspect,zoom,pip,surround,flare,layers]=view;
        // Each group stores visible poses, near and far casters, then the
        // optic copy. Only the casters face the sun. Keep both colour lists
        // and distant crown projections in place when the camera is fixed.
        for(auto& list:shadowTrees) list.clear();
        if(shadowsOnly) {
            for(int i=0;i<treeGroups;++i) {
                groups[i].placements.resize(groups[i].visible);
                groups[i].casters={};
            }
            if(!layers) return;
        } else {
            diagnosticCrowns=diagnosticLens=0;
            for(auto& roots:farRoots) roots.clear();
            for(int i=0;i<treeGroups;++i) { groups[i].placements.clear(); groups[i].lens.clear(); }
        }
        auto maps=shadowRegions(eye,sun,flare);
        float tangent=view.mainSlope(),ratio=view.mainAspect(),lensSlope=view.lensSlope();
        auto insideLens=[&](Vec centre,float radius){
            return pip && inView(centre,forward,right,lensSlope,1,radius);
        };
        const auto& config=assets();
        // PiP extends individual trees inside the optic only. The main
        // projection retains exactly the same trees as an unscoped view.
        float individual=std::min(config.canopyRange,island::nearStands*std::max(zoom,view.mainZoom()));
        if(shadowsOnly) individual=std::min(individual,island::nearStands);
        float mainRange=std::min(config.canopyRange,island::nearStands*view.mainZoom());
        auto farTree=[&](const Tree& tree,Vec d,float width,float r) {
            Vec centre=d+Vec{0,9*tree.scale,0};
            float radius=tree.scale*crownRadius(width);
            bool main=inView(centre,forward,right,tangent,ratio,radius);
            bool lens=r>lensTreeRange2 && insideLens(centre,radius);
            if(!main && !lens) return;
            auto& g=groups[cardStart+tree.species];
            auto pose=crown(tree,d,width);
            if(main) g.placements.push_back(pose);
            if(lens) g.lens.push_back(pose);
        };
        // Shadows follow light-space coverage, never viewing direction or
        // scope magnification. Keep off-camera trees that project into a map.
        auto placeTree=[&](const Tree& t,bool colour=true,unsigned shadows=3){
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
            auto model=[&](){return Plant{t.root,{t.scale,std::cos(t.angle),std::sin(t.angle)},{}};};
            Vec bound=d+Vec{0,9*t.scale,0};
            float radius=crownRadius(1)*t.scale;
            bool main=colour && r<=mainRange*mainRange && inView(bound,forward,right,tangent,ratio,radius);
            bool lens=colour && insideLens(bound,radius);
            if(main || lens) {
                float jitter=config.regional ? .88f+.24f*std::abs(std::sin(t.angle*3)) : 1.f;
                auto submit=[&](int level,bool secondary,float fade){
                    auto& g=groups[level==cardLevel ? cardStart+t.species : level*variants+variant];
                    if(config.regional && level!=cardLevel) {
                        // Cards tilt towards the observer and keep their broader test.
                        PageBounds box{t.root+Vec{0,(g.high+g.low)*t.scale*.5f,0},
                                       Vec{g.radius,(g.high-g.low)*.5f,g.radius}*t.scale};
                        if(!box.visible(eye,forward,right,secondary ? lensSlope : tangent,secondary ? 1.f : ratio)) return;
                    }
                    Plant pose=level==cardLevel ? crown(t,d) : model();
                    // Meshes have no tilt. Individual cards are always one
                    // crown wide, leaving a negative width for the handoff.
                    if(level!=cardLevel) pose.velocity.z=fade;
                    else if(fade>0) pose.velocity.y=-fade;
                    (secondary ? g.lens : g.placements).push_back(pose);
                };
                auto append=[&](float magnification,bool secondary){
                    float fade;
                    int level=treeDetail(range2,height*jitter,magnification,config.regional,&fade);
                    submit(level,secondary,-fade);
                    if(fade>0) submit(level+1,secondary,fade);
                };
                if(main) append(view.mainZoom(),false);
                if(lens) append(zoom,true);
            }
            if(!shadows || r>island::nearStands*island::nearStands) return; // Zoom must not extend the sun maps.
            for(int i=0;i<layers;++i) {
                if(!(shadows & (1u<<i))) continue;
                auto& m=maps[i];
                if(!m.covers(center,4.5f*t.scale,11.f*t.scale)) continue;
                bool distant=i && flare.y<=0;
                int level=distant ? 3 : (range2<height*height ? 1 : 2);
                if(config.regional && range2>height*height*3.f) level=3;
                if(range2>height*height*(config.regional ? (distant ? 4.f : 9.f) : 36.f))
                    shadowTrees[i].push_back({cardStart+t.species,crown(t,m.light*-1.f)});
                else shadowTrees[i].push_back({level*variants+variant,model()});
            }
        };
        for(auto& [cell,indices]:*clusters) {
            float x=cell.first*64+32-eye.x,z=cell.second*64+32-eye.z;
            if(x*x+z*z>(individual+46)*(individual+46)) continue;
            for(auto index:indices) placeTree((*forest)[index],!shadowsOnly);
        }
        float scale=0;
        if(config.regional) {
            individual=std::min(individual,768.f);
            mainRange=std::min(mainRange,768.f);
            scale=island::maximumStandScale(config);
            float pad=crownRadius(1)*scale,bottom=-island::activeMap().roadLevel-pad;
            island::nearbyStands(eye,individual,[&](int i,int j,float x,float z) {
                constexpr float nearLimit=island::nearStands+46;
                bool nearby=x*x+z*z<=nearLimit*nearLimit;
                // Always retain possible shadow casters. Only stands past
                // the exterior's actual range are exclusive to the lens.
                bool lensOnly=pip && x*x+z*z>(mainRange+46)*(mainRange+46);
                if(!nearby && !view.column(x,z,32+pad,bottom,lensOnly ? lensSlope : tangent,lensOnly ? 1.f : ratio)) return;
                auto& cell=island::stand(i,j);
                if(cell.trees.empty()) return;
                Vec centre{i*64.f+32,(cell.low+cell.high)*.5f,j*64.f+32};
                float radius=std::hypot(46+cell.pad,(cell.high-cell.low)*.5f);
                bool colour=!shadowsOnly && inView(centre-eye,forward,right,tangent,ratio,radius+cell.pad);
                unsigned shadows=0;
                if(nearby) for(int k=0;k<layers;++k) {
                    if(maps[k].covers(centre,radius,radius)) shadows|=1u<<k;
                }
                if(colour || shadows) for(auto& tree:cell.trees) placeTree(tree,colour,shadows);
            });
        }
        if(!shadowsOnly) lensTreeRange2=individual*individual;
        if(!shadowsOnly && config.regional) {
            float limit=std::min(assets().canopyRange,assets().landscapeRange>0 ? assets().landscapeRange : 100000.f);
            int cx=int(std::floor(eye.x/512)),cz=int(std::floor(eye.z/512));
            int n=int(std::ceil(limit/512))+1;
            auto& map=island::activeMap();
            const auto& ground=map.plan.ground;
            float pad=crownRadius(64/6.f)*scale;
            for(int j=cz-n;j<=cz+n;++j) for(int i=cx-n;i<=cx+n;++i) {
                float x=i*512+256,z=j*512+256;
                if(std::max(std::abs(x+ground.originX),std::abs(z+ground.originZ))>ground.half+256) continue;
                float range=std::hypot(x-eye.x,z-eye.z);
                if(range>limit+363 || range+363<=mainRange ||
                   !view.column(x-eye.x,z-eye.z,256+pad,-map.roadLevel-pad,tangent,ratio)) continue;
                // Split only blocks that straddle a distance band.
                for(int stride:{16,32,64}) {
                  float low=stride==16 ? 0.f : stride==32 ? 1550.f : 3700.f;
                  float high=stride==16 ? 1850.f : stride==32 ? 4300.f : limit;
                  if(range+363<low || range-363>high) continue;
                  auto& block=island::crowns(i,j,stride);
                  if(block.trees.empty()) continue;
                  float spread=crownRadius(stride/6.f)*block.scale;
                  PageBounds box{{x,(block.low+block.high)*.5f,z},
                                 {256+spread,(block.high-block.low)*.5f+spread,256+spread}};
                  if(!box.visible(eye,forward,right,tangent,ratio)) continue;
                  for(auto& t:block) {
                    Vec d=t.root-eye;
                    float r=length2(d.x,d.z);
                    if(r<=mainRange*mainRange || r>limit*limit) continue;
                    // Most crowns are outside both overlap bands.
                    int spacing=r<1550.f*1550 ? 16 : r<3700.f*3700 ? 32 : 64;
                    if((r>=1550.f*1550 && r<1850.f*1850) || (r>=3700.f*3700 && r<4300.f*4300)) {
                        float distance=std::sqrt(r);
                        float phase=island::grove(t.root.x,t.root.z,60);
                        spacing=distance<1550+300*phase ? 16 : distance<3700+600*phase ? 32 : 64;
                    }
                    if(stride!=spacing) continue;
                    if(!indirectCrowns) farTree(t,d,stride/6.f,r);
                    else {
                        Vec centre=d+Vec{0,9*t.scale,0};
                        float radius=t.scale*crownRadius(stride/6.f);
                        if(!inView(centre,forward,right,.62f,aspect,radius)) continue;
                        farRoots[t.species].push_back({t.root,t.scale,t.angle,stride/6.f});
                        // Profiling mirrors the final GPU tests for HUD counts.
                        // No query, readback or authority depends on these.
                        if(profiling) {
                            diagnosticCrowns+=inView(centre,forward,right,tangent,ratio,radius);
                            diagnosticLens+=r>lensTreeRange2 && insideLens(centre,radius);
                        }
                    }
                  }
                }
            }
        }
        if(!shadowsOnly) for(auto& t:*canopy) {
            Vec d=t.root-eye;
            float r=length2(d.x,d.z);
            if(r<=mainRange*mainRange || r>assets().canopyRange*assets().canopyRange) continue;
            farTree(t,d,assets().canopyGroup/8.f,r);
        }
        // Keep small near batches front to back. Do not sort thousands
        // of remote crowns or change either shadow list.
        if(!shadowsOnly && config.regional) for(int i=0;i<cardStart;++i) {
            auto order=[&](std::vector<Plant>& list){
                auto depth=[&](const Plant& p){return infantry::dot(p.point-eye,forward);};
                if(list.size()>1) std::sort(list.begin(),list.end(),[&](auto& a,auto& b){return depth(a)<depth(b);});
            };
            order(groups[i].placements);
            order(groups[i].lens);
        }
        // The renderer uploads each group only once, in draw order.
        for(int i=0;i<treeGroups;++i) {
            auto& g=groups[i];
            g.visible=int(g.placements.size());
            g.casters={};
        }
        for(int i=0;i<layers;++i) for(auto& caster:shadowTrees[i]) {
            auto& g=groups[caster.group];
            ++g.casters[i];
            g.placements.push_back(caster.pose);
        }
    }
    struct CoverState {
        const island::Understory* cells;
        uint64_t version;
        const Soil* soil;
        unsigned revision,epoch;
        int64_t step;
        bool operator==(const CoverState&) const=default;
    };
    std::optional<View> lastView;
    std::optional<CoverState> lastCover;
    bool coverChanged{},projectionChanged{};
    std::vector<Caster> coverCasters;
    // A renderer pins a single immutable forest and package. The 8 m
    // close cells can still finish streaming while the player stands still.
    template<class Upload> void vegetation(const RenderFrame& frame,float aspect,Upload upload) {
        if(!forest) return;
        auto& p=frame.player;
        Vec sun=frame.lighting.caster();
        int layers=shadowLayers(frame.lighting,sun);
        // A moving sun below the horizon cannot change a caster list.
        View current{p.camera(),p.gaze(),p.earAxis(),layers ? sun : Vec{},aspect,p.observing ? Player::zoom : 1.f,
                     p.observing && frame.pip,p.observing && !frame.pip ? 1.f : p.viewScale(),
                     frame.lighting.sharedShadows() ? frame.lighting.nightCaster : Vec{},layers};
        auto soil=frame.marks;
        CoverState close{frame.understory,frame.coverRevision,soil,
                         soil?soil->revision:0,soil?soil->restoreEpoch:0,soil?soil->weather.step:0};
        bool trees=lastView!=current;
        bool contactsChanged=lastView && lastView->contactLayers()!=current.contactLayers();
        projectionChanged=trees;
        if(trees && lastView) {
            auto previous=*lastView;
            previous.sun=current.sun;
            previous.flare=current.flare;
            previous.layers=current.layers;
            projectionChanged=previous!=current;
        }
        coverChanged=lastCover!=close;
        // A remote tyre track can advance the world revision every tick.
        // Check only resident cell versions before touching individual plants.
        if(!projectionChanged && coverChanged && lastCover && soil && close.cells &&
           close.cells==lastCover->cells && close.version==lastCover->version &&
           soil==lastCover->soil && close.epoch==lastCover->epoch &&
           close.revision>=lastCover->revision) {
            coverChanged=false;
            for(const auto& [key,plants]:*close.cells) {
                auto local=soil->versionFor(key.first,key.second,8);
                if(local>lastCover->revision || (local && close.step!=lastCover->step)) {
                    coverChanged=true;
                    break;
                }
            }
            if(!coverChanged) lastCover=close;
        }
        if(!trees && !coverChanged) return;
        ScopeTime timer{workStats.visibility};
        if(trees) {
            auto started=profileStart();
            place(current,!projectionChanged);
            counters.treesMs=millisecondsSince(started);
            lastView=current;
        }
        // Ground clumps use a fixed caster radius. Rock bounds also depend
        // on light direction, so keep refreshing them on those maps.
        bool refreshCover=projectionChanged || coverChanged || contactsChanged || rocks;
        if(refreshCover) {
            auto started=profileStart();
            for(int i=treeGroups;i<instanceGroups;++i) {
                auto& g=groups[i];
                g.visible=0; g.casters={}; g.placements.clear(); g.lens.clear();
            }
            coverCasters.clear();
            placeCover(frame,aspect,current.contactLayers());
            if(rocks) placeRocks(current);
            counters.coverMs=millisecondsSince(started);
            lastCover=close;
        }
        int end=refreshCover ? instanceGroups : treeGroups;
        for(int i=trees ? 0 : treeGroups;i<end;++i) {
            auto& list=groups[i].placements;
            auto& lens=groups[i].lens;
            if(!lens.empty()) list.insert(list.end(),lens.begin(),lens.end());
            if(list.empty()) continue;
            auto bytes=list.size()*sizeof(Plant);
            counters.instanceBytes+=bytes;
            upload(i,list.data(),bytes);
        }
    }
    // Only visible transforms enter the existing instance stream. Consecutive
    // layers at a common anchor collapse to one distant silhouette per view.
    void placeRocks(const View& v) {
        const auto& field=*rocks;
        const auto maps=shadowRegions(v.eye,v.sun,v.flare);
        for(auto& s:shadowTrees) s.clear();
        float range=assets().landscapeRange>0 ? assets().landscapeRange : 100000.f;
        float scope=.62f/v.zoom*std::min(1.f,v.aspect)*(v.pip ? .81f : 1.f);
        for(auto& cell:field.cells) {
            Vec offset=cell.centre-v.eye;
            float rad=204+(cell.high-cell.low)*.5f;
            float dist2=infantry::dot(offset,offset);
            bool visible=dist2<=(range+rad)*(range+rad) &&
                         inView(offset,v.forward,v.right,.62f,v.aspect,rad);
            bool shadow=v.layers && field.shadow>0 && dist2<=(field.shadow+rad)*(field.shadow+rad);
            if(!visible && !shadow) continue;
            for(size_t i=0;i<cell.blocks.size();) {
                auto& b=cell.blocks[i++];
                float h=b.height,width=b.rx,depth=b.rz;
                size_t first=i-1;
                while(i<cell.blocks.size()) {
                    auto& next=cell.blocks[i];
                    if(next.base.x!=b.base.x || next.base.z!=b.base.z || next.shape!=b.shape ||
                       std::abs(next.base.y+next.height-b.base.y)>34 || next.base.y<b.base.y ||
                       next.base.y>b.base.y+h) break;
                    h=std::max(h,next.base.y+next.height-b.base.y);
                    width=std::max(width,next.rx);
                    depth=std::max(depth,next.rz);
                    ++i;
                }
                Vec mid=b.base+Vec{0,h*.5f,0},d=mid-v.eye;
                float r=width+depth+h*.5f+4+std::abs(b.tilt),dd=infantry::dot(d,d);
                float size=std::max({width*2,depth*2,h})/1.24f;
                int group=rockStart+b.shape*2;
                auto pose=[](const RockBlock& a){return Plant{a.base,{a.tilt,a.rx*a.c,a.rx*a.s},{a.height,a.rz,a.shear}};};
                auto draw=[&](float zoom,bool lens){
                    float projected=size*zoom;
                    if(projected*projected<dd*field.visibility*field.visibility) return;
                    bool coarse=projected*projected<dd*field.detail*field.detail;
                    auto& g=groups[group+coarse];
                    auto& list=lens ? g.lens : g.placements;
                    if(coarse) list.push_back({b.base,{b.tilt,width*b.c,width*b.s},{h,depth,b.shear}});
                    else for(size_t k=first;k<i;++k) list.push_back(pose(cell.blocks[k]));
                    if(!lens) g.visible=int(list.size());
                };
                if(visible && dd<=(range+r)*(range+r) && inView(d,v.forward,v.right,.62f,v.aspect,r)) {
                    bool optic=v.zoom>1 && inView(d,v.forward,v.right,scope,1,r);
                    if(v.pip || v.zoom<=1 || optic) draw(v.pip ? 1.f : v.zoom,false);
                    if(v.pip && optic) draw(v.zoom,true);
                }
                if(!shadow || dd>(field.shadow+r)*(field.shadow+r)) continue;
                for(int j=0;j<v.layers;++j) {
                    if(!maps[j].covers(mid,r,r)) continue;
                    for(size_t k=first;k<i;++k) shadowTrees[j].push_back({group+int(!field.shapes[b.shape].skin[1].empty()),pose(cell.blocks[k])});
                }
            }
        }
        for(int j=0;j<v.layers;++j) for(auto& c:shadowTrees[j]) {
            auto& g=groups[c.group];
            ++g.casters[j];
            g.placements.push_back(c.pose);
        }
    }
    void placeCover(const RenderFrame& frame,float aspect,int layers) {
        if(!frame.understory || frame.understory->empty()) return;
        auto& player=frame.player;
        Vec eye=player.camera(),forward=player.gaze(),right=player.earAxis();
        float range=assets().detailRange;
        auto* soil=frame.marks;
        for(auto& [key,plants]:*frame.understory) {
            // Reject whole 8 m cover cells only when outside the colour
            // frustum AND beyond the contact shadow footprint.
            float x=key.first+4-eye.x,z=key.second+4-eye.z;
            float distance=x*x+z*z;
            if(distance>(range+6)*(range+6)) continue;
            bool changed=soil && !soil->tiles.empty() && soil->versionFor(key.first,key.second,8);
            for(auto& plant:plants) {
                Vec d=plant.base-eye;
                float r2=infantry::dot(d,d);
                if(r2>=range*range) continue;
                // A sphere about the root encloses the whole bent prototype.
                // Distance fading and flattening can only shrink the bound.
                float radius=groups[treeGroups+plant.form].radius*plant.rotation.x;
                bool scope=player.observing && inView(d,forward,right,.62f/Player::zoom*std::min(1.f,aspect)*(frame.pip ? .81f : 1.f),1,radius);
                bool visible=inView(d,forward,right,.62f,aspect,radius) && (!player.observing || frame.pip || scope);
                bool shadow=layers && r2<64 && plant.form!=island::grit;
                if(!visible && !shadow) continue;
                int form=plant.form;
                // Switch at a constant apparent size. Keep the six main
                // blades and their tips in both meshes.
                if(form==island::tuft && r2>49*plant.rotation.x*plant.rotation.x) form=island::shortTuft;
                Vec root=plant.base;
                float upright=1;
                if(changed) {
                    root.y-=soil->depression(root.x,root.z);
                    if(form<=island::frond)
                        upright-=.91f*soil->sample(root).flattened(soil->weather.step,assets().recoveryHours);
                }
                Vec pose=plant.rotation;
                pose.x*=saturate((range-std::sqrt(r2))*5/range);
                Plant item{root,pose,{upright,0,0}};
                auto& group=groups[treeGroups+form];
                if(visible) { group.placements.push_back(item); ++group.visible; }
                if(visible && scope && frame.pip) group.lens.push_back(item);
                if(shadow) coverCasters.push_back({treeGroups+form,item});
            }
        }
        for(int i=0;i<layers;++i) for(auto& c:coverCasters) {
            auto& g=groups[c.group];
            ++g.casters[i];
            g.placements.push_back(c.pose);
        }
    }
    struct LitVertex { infantry::BodyVertex source; Vec normal; };
    // Bake node transforms once per unique resource. Instances only select
    // an index range and supply a pose, including in the optic and shadow views.
    struct Span { unsigned first{},count{}; };
    struct Subset {unsigned first,count,image,material; uint8_t sampler{};};
    std::array<bool,256> modelSamplers{};
    std::vector<Subset> subsets;
    std::vector<const std::vector<unsigned char>*> propImages;
    struct Prop {
        std::array<Span,6> levels{};
        Vec at{};
        float radius{};
        Span select(Vec eye,float slope,bool shadow) const {
            float size=radius/std::max(.001f,infantry::length(at-eye)*slope);
            int i=shadow ? 5 : size>.24f ? 0 : size>.12f ? 1 : size>.06f ? 2 : size>.03f ? 3 : 4;
            while(i && !levels[i].count) --i;
            return levels[i];
        }
    };
    std::vector<model::Palette> palettes;
    void prepareSkins() {
        for(auto& instance:assets().models) palettes.emplace_back(instance);
    }
    std::vector<Prop> props;
    std::vector<ParticleSprite> propPoses;
    // Pack changed poses in pages shared by all projections. A page contains
    // three RGBA texels per joint and one row per wearer. No per-body images.
    static constexpr unsigned pageSize=64;
    struct SkinPage {
        std::vector<model::Rows> data;
        std::vector<infantry::Pose> previous;
        std::vector<Dressed::Sample> samples;
    };
    std::vector<SkinPage> skins;
    std::span<const Dressed> subjects;
    bool skinChanged{};
    std::vector<unsigned> lastOutfit;
    std::vector<model::Look> lastLooks;
    static void retarget(const infantry::Pose& p,model::Rows* rows) {
        const infantry::Frame* frame[]={&p.pelvis,&p.chest,&p.head,&p.thigh[0],&p.thigh[1],
            &p.shin[0],&p.shin[1],&p.boot[0],&p.boot[1],&p.sleeve[0],&p.sleeve[1],
            &p.forearm[0],&p.forearm[1],&p.hand[0],&p.hand[1]};
        auto& source=assets();
        // Align each authored segment with both solved ends. In particular
        // a sloping bind arm may be shorter than the arm in the physical rig.
        if(infantry::dot(p.thigh[1].o-p.thigh[0].o,p.pelvis.x)<0)
            for(unsigned k=3;k<15;k+=2) std::swap(frame[k],frame[k+1]);
        // Handling copies the weapon axes to each attached grip. Keep
        // released hands and skeletons without a grip profile unchanged.
        bool closed[2]{};
        std::array<model::Rows,15> byRole;
        for(unsigned k=0;k<15;k++) {
            auto f=*frame[k];
            auto o=source.skeleton.anchors[k];
            if(k>=13 && source.skeleton.palm>0 && f.z==p.weapon.z && f.x==p.weapon.x){
                closed[k-13]=true;
                f.o=f.o-f.z*source.skeleton.palm;
                auto up=f.y;f.y=f.z*(-1);f.z=up;
            }
            if(k<=1) f.x=f.x*source.wearer.build;
            if((k>=3 && k<=6) || (k>=9 && k<=12)) {
                auto delta=source.skeleton.anchors[k+2]-o;
                auto dir=frame[k+2]->o-f.o;
                if(std::abs(delta.y)>.08f && infantry::length(dir)<.65f)
                    f.y=(dir-f.x*delta.x-f.z*delta.z)*(1.f/delta.y);
            }
            auto t=f.o-f.x*o.x-f.y*o.y-f.z*o.z;
            byRole[k]={model::Q{f.x.x,f.y.x,f.z.x,t.x},model::Q{f.x.y,f.y.y,f.z.y,t.y},
                       model::Q{f.x.z,f.y.z,f.z.z,t.z}};
        }
        auto* dst=rows;
        for(auto& link:source.skeleton.joints) *dst++=byRole[link.role];
        if(closed[0] || closed[1])for(auto& finger:source.skeleton.fingers){
            if(!closed[source.skeleton.joints[finger.joint].role-13])continue;
            for(auto& row:rows[finger.joint]){
                float x=row[0],y=row[1];
                row[0]=x*finger.cosine+y*finger.sine;
                row[1]=y*finger.cosine-x*finger.sine;
                row[3]+=x*finger.x+y*finger.y;
            }
        }
        for(auto& correction:source.skeleton.corrections) {
            auto& result=rows[correction.joint];
            for(auto& row:result) {
                auto original=row;
                for(unsigned c=0;c<4;++c) {
                    auto* b=correction.bind.data()+4*c;
                    row[c]=original[0]*b[0]+original[1]*b[1]+original[2]*b[2]+original[3]*b[3];
                }
            }
        }
    }
    template<class Upload> void animate(std::span<const Dressed> people,Upload upload) {
        skinChanged=lastOutfit.size()!=people.size();
        lastOutfit.resize(people.size());
        lastLooks.resize(people.size());
        for(size_t i=0;i<people.size();i++) {
            skinChanged|=lastOutfit[i]!=people[i].layers;
            lastOutfit[i]=people[i].layers;
            if(lastLooks[i]!=people[i].look) {lastLooks[i]=people[i].look;skinChanged=true;}
        }
        subjects=people;
        auto joints=assets().skeleton.joints.size();
        if(!joints || people.empty()) return;
        unsigned n=unsigned((people.size()+pageSize-1)/pageSize);
        if(n>skins.size()) skins.resize(n);
        for(unsigned i=0;i<n;i++) {
            auto& page=skins[i];
            auto count=std::min<size_t>(pageSize,people.size()-i*pageSize);
            bool dirty=false;
            if(page.previous.size()<count) {
                size_t capacity=1;
                while(capacity<count) capacity*=2;
                page.previous.resize(capacity);
                page.samples.resize(capacity);
                page.data.resize(capacity*joints);
                dirty=true;
            }
            bool resized=dirty;
            for(unsigned k=0;k<count;k++) {
                auto& subject=people[i*pageSize+k];
                auto& next=subject.joints;
                // Shared buckets keep entire skin pages clean between updates.
                // Immediate refresh for identity, rate, teleport and large pose changes.
                if(!resized && subject.sample.rate && page.samples[k]==subject.sample) {
                    auto delta=next.head.o-page.previous[k].head.o;
                    if(infantry::dot(delta,delta)<.04f) continue;
                }
                page.samples[k]=subject.sample;
                if(!resized && page.previous[k]==next) continue;
                retarget(next,page.data.data()+k*joints);
                page.previous[k]=next;
                dirty=true;
            }
            skinChanged|=dirty;
            if(dirty) upload(i,unsigned(joints)*3,unsigned(page.previous.size()),page.data.data());
        }
    }
    // Adjacent visible pieces using the same atlas share an indexed draw.
    template<class Draw> void drawLayers(Span span,const model::Instance& subject,unsigned show,Draw draw,const model::Look* look=nullptr) const {
        Subset run{};
        for(unsigned k=0;k<span.count;++k) {
            auto sub=subsets[span.first+k];
            if(!subject.layers.empty() && !(subject.layers[sub.material]&show)) continue;
            if(!subject.sections.empty() && !subject.sections[sub.material].visible(look ? *look : subject.defaults)) continue;
            if(run.count && run.image==sub.image && run.sampler==sub.sampler && run.first+run.count==sub.first) run.count+=sub.count;
            else {if(run.count) draw(run);run=sub;}
        }
        if(run.count) draw(run);
    }
    // Store each image once regardless of how many pieces or wrap modes use it.
    unsigned imageIndex(const model::Asset& asset,model::Key material) {
        auto id=asset.materials[material].images[0];
        if(id==model::none) return id;
        modelSamplers[asset.materials[material].sampler.key()]=true;
        auto* data=&asset.images[id];
        auto it=std::find_if(propImages.begin(),propImages.end(),[&](auto* other){
            return other==data || *other==*data;
        });
        unsigned index=unsigned(it-propImages.begin());
        if(it==propImages.end()) propImages.push_back(data);
        return index;
    }
    std::map<const model::Asset*,std::vector<unsigned>> vehicleImages;
    void registerVehicles() {
        auto add=[&](const SessionAssets& files){
            auto* a=files.vehicleAsset.get();
            if(!a || vehicleImages.contains(a)) return;
            auto& ids=vehicleImages[a];
            ids.resize(a->materials.size(),model::none);
            // RigidAsset builds its moving sections from the named base meshes.
            for(auto& p:a->levels[0]) ids[p.material]=imageIndex(*a,p.material);
        };
        add(assets());
        for(auto& other:assets().fleet) add(other);
    }
    // Opaque shadows ignore paint. For colour, keep all the untextured
    // geometry between successive painted panels in a single draw.
    template<class Draw> void actorLayers(std::span<const ActorSurface> surfaces,unsigned count,Draw draw) const {
        unsigned first=0;
        for(auto& span:surfaces) {
            if(first<span.first) draw(first,span.first-first,model::none,0);
            draw(span.first,span.count,vehicleImages.at(span.asset)[span.material],span.asset->materials[span.material].sampler.key());
            first=span.first+span.count;
        }
        if(first<count) draw(first,count-first,model::none,0);
    }
    void packProps(std::vector<LitVertex>& verts,std::vector<unsigned>& indices) {
        std::map<const model::Asset*,Prop> seen;
        auto& session=assets();
        for(size_t slot=0;slot<session.models.size()+size_t(bool(session.wearer.asset));slot++) {
            bool live=slot==session.models.size();
            auto& item=live ? session.wearer : session.models[slot];
            auto& a=*item.asset;
            auto [it,fresh]=seen.try_emplace(&a);
            auto& geometry=it->second;
            if(fresh) for(unsigned i=0;i<6;++i) {
                auto& span=geometry.levels[i];
                span.first=unsigned(subsets.size());
                for(auto& p:a.levels[i]) {
                    auto& m=a.nodes[p.node].world;
                    Vec x{m[0],m[1],m[2]},y{m[4],m[5],m[6]},z{m[8],m[9],m[10]};
                    Vec u=infantry::cross(y,z),v=infantry::cross(z,x),w=infantry::cross(x,y);
                    bool flip=infantry::dot(x,u)<0;
                    auto& c=a.materials[p.material].colour;
                    Vec colour{c[0],c[1],c[2]};
                    unsigned id=imageIndex(a,p.material),first=unsigned(indices.size());
                    if(subsets.size()>span.first && subsets.back().image==id && subsets.back().material==p.material) subsets.back().count+=unsigned(p.indices.size());
                    else subsets.push_back({first,unsigned(p.indices.size()),id,p.material,a.materials[p.material].sampler.key()});
                    unsigned base=unsigned(verts.size());
                    for(auto& vertex:p.vertices) {
                        auto n=vertex.normal;
                        n=u*n.x+v*n.y+w*n.z;
                        n=n*((flip?-1.f:1.f)/std::max(1e-20f,infantry::length(n)));
                        auto pos=model::point(m,vertex.position);
                        geometry.radius=std::max(geometry.radius,infantry::length(pos));
                        if(!p.influences.empty()) {
                            auto& inf=p.influences[&vertex-p.vertices.data()];
                            unsigned offset=0;
                            for(unsigned j=0;j<a.nodes[p.node].skin;j++) offset+=unsigned(a.skins[j].joints.size());
                            auto pack=[&](unsigned k,float channel) {
                                return float((unsigned(std::sqrt(channel)*255+.5f)<<16) |
                                    (((unsigned(inf.weight[k])+128)/257)<<8) | (offset+inf.joint[k]));
                            };
                            Vec packed{pack(0,colour.x),pack(1,colour.y),pack(2,colour.z)};
                            verts.push_back({{vertex.position,packed,id==model::none ? 5.5f : 5.75f,
                                {vertex.uv[0],vertex.uv[1],pack(3,0)}},vertex.normal});
                        } else verts.push_back({{pos,colour,5,{vertex.uv[0],vertex.uv[1],id==model::none ? 0.f : 1.f}},n});
                    }
                    for(unsigned j=0;j<p.indices.size();j+=3)
                        for(unsigned k=0;k<3;k++) indices.push_back(base+p.indices[j+(flip?2-k:k)]);
                }
                span.count=unsigned(subsets.size())-span.first;
            }
            auto prop=geometry;
            prop.at=item.at;
            prop.radius*=item.scale;
            props.push_back(prop);
            if(live) {
                for(unsigned row=0;row<pageSize;row++)
                    propPoses.push_back({{},{1,1,0},{float(row),1,0},{},{}});
            } else propPoses.push_back({item.at,{item.scale,std::cos(item.yaw),std::sin(item.yaw)},{},{},{}});
        }
    }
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
        if constexpr(std::is_same_v<V,Vertex>) smoothTrack();
    }
    static bool wallMaterial(float m) {return m==0 || (m>=2 && m<3);}

    // Estimate how much sky a rectangular overhang hides from a wall.
    // Query the immutable index across page edges, never streamed trees.
    // A roof must cover the entire panel on its outward side. This keeps
    // shelter off the opposite face and stops narrow trim darkening a wall.
    void shelter(const Landmarks& solids,const island::SiteGround* pads=nullptr,Vec datum={}) {
        for(size_t i=0;i+6<=staging.size();i+=3) {
            auto* face=staging.data()+i;
            if(!wallMaterial(face->source.material)) continue;
            auto a=face[0].source.pos,c=face[2].source.pos;
            if(a.y==c.y || (a.x!=c.x && a.z!=c.z) || face->normal.y!=0 ||
               a!=face[3].source.pos || c!=face[4].source.pos) continue;
            i+=3;
            // Shapes::box starts its two negative faces at the bottom and
            // its two positive faces at the top, with two-sided normals.
            float sign=a.y<c.y ? -1.f : 1.f;
            Vec n=a.x==c.x ? Vec{sign,0,0} : Vec{0,0,sign};
            auto p=(a+c)*.5f+n*.02f;
            float top=std::max(a.y,c.y),bottom=std::min(a.y,c.y);
            float upper=0,lower=0;
            solids.visit(p.x-24,p.z-24,p.x+24,p.z+24,[&](const Landmark& roof) {
                if(roof.form!=Form::container) return;
                auto l=roof.bounds.lo,h=roof.bounds.hi;
                if(l.y<top-.01f || l.y>top+5 ||
                   p.x<=l.x || p.z<=l.z || p.x>=h.x || p.z>=h.z ||
                   std::min(a.x,c.x)<l.x-.01f || std::max(a.x,c.x)>h.x+.01f ||
                   std::min(a.z,c.z)<l.z-.01f || std::max(a.z,c.z)>h.z+.01f) return;
                float reach=infantry::dot(n,(sign>0 ? h : l)-p);
                if(reach<.1f) return;
                auto covered=[&](float height) {
                    float gap=std::max(0.f,l.y-height);
                    return .46f*(1-gap/std::sqrt(gap*gap+reach*reach));
                };
                upper=std::max(upper,covered(top));
                lower=std::max(lower,covered(bottom));
            },false);
            float x=p.x+datum.x,z=p.z+datum.z;
            float floor=pads && pads->bare(x,z) ?
                pads->grade(int(std::round(x)),int(std::round(z)),0)-datum.y : bottom-1;
            if(!upper && bottom>=floor+.45f) continue;
            // Interpolate signed floor distance, not a dark gradient across
            // the entire panel. Leave packed tint, UVs and material intact.
            for(int j=0;j<6;j++) {
                auto& v=face[j].source;
                v.pattern={v.pos.y==top ? upper : lower,floor+.45f-v.pos.y,-2048.f};
            }
        }
    }
    // Fixed scenes have no survey. Index their horizontal quads only at
    // upload. Replacing the mesh starts fresh with prepare's empty patterns.
    void staticShelter() {
        Landmarks roofs;
        for(size_t i=0;i+6<=staging.size();i+=3) {
            auto* f=staging.data()+i;
            if(!wallMaterial(f->source.material) || f->normal.y>-.9999f) continue;
            auto a=f[0].source.pos,c=f[2].source.pos;
            if(a!=f[3].source.pos || c!=f[4].source.pos || a.y!=c.y ||
               f[1].source.pos.z!=a.z || f[5].source.pos.x!=a.x ||
               c.x-a.x<.1f || c.z-a.z<.1f || c.x-a.x>48 || c.z-a.z>48) continue;
            roofs.add({{a,c},Form::container,0});
            i+=3;
        }
        if(!roofs.cells.empty()) shelter(roofs);
    }
    // Graded track grids share the same smooth shading as regional pages.
    // Accumulate once per grid corner during upload, never on a redraw.
    void smoothTrack() {
        if(staging.empty() || staging.front().source.material!=13.5f) return;
        size_t end=0,width=0;
        while(end+5<staging.size() && staging[end].source.material==13.5f) {
            if(staging[end].source.pos.z==staging.front().source.pos.z) ++width;
            end+=6;
        }
        if(!width || end%(6*width)) return;
        std::vector<Vec> sums((width+1)*(1+end/(6*width)));
        auto visit=[&](auto action) {
            for(size_t i=0;i<end;i+=6) {
                size_t a=i/6+i/(6*width),b=a+1,c=b+width+1,d=c-1;
                size_t j=i;
                for(size_t k:{a,b,c,a,c,d}) action(staging[j++],sums[k]);
            }
        };
        visit([](const LitVertex& v,Vec& sum){sum=sum+v.normal;});
        for(auto& n:sums) n=infantry::unit(n);
        visit([](LitVertex& v,Vec n){v.normal=n;});
    }
    // Regional terrain emits ACB, ADC. Only B and D need distinct flat
    // normals. Rotate triangles so the correct corner provokes each face.
    static constexpr unsigned quadLimit=16384;
    static auto quadOrder(bool first) {
        std::vector<uint16_t> order;
        order.reserve(6*quadLimit);
        for(unsigned i=0;i<4*quadLimit;i+=4)
            for(auto k:first ? std::array{2,0,1,3,1,0} : std::array{0,1,2,1,0,3})
                order.push_back(uint16_t(i+k));
        return order;
    }
    // Sum the two axis slopes at each corner instead of weighting one
    // diagonal twice. Only the refined 32 m pages need a sparse lookup.
    struct Corner { unsigned id{}; Vec sum{}; };
    std::vector<Corner> corners;
    void smoothGround(island::PatchKey key,const island::Boundary& edges,const Soil* soil,size_t stride) {
        constexpr int n=island::patchSide;
        const float step=float(key.width)/n;
        bool fine=key.width==32 && staging.size()!=(n*n+4*n)*stride;
        size_t slots=fine ? std::bit_ceil(2*staging.size()) : (n+1)*(n+1);
        corners.assign(slots,{});
        auto corner=[&](Vec p)->Vec& {
            float x=p.x-key.x,z=p.z-key.z;
            if(!fine) return corners[int(z/step)*(n+1)+int(x/step)].sum;
            // 25 mm is the common divisor of live and authored grids.
            unsigned id=1+unsigned(x*40+.5f)+1281*unsigned(z*40+.5f);
            size_t k=(id*2654435761u)&(slots-1);
            while(corners[k].id && corners[k].id!=id) k=(k+1)&(slots-1);
            corners[k].id=id;
            return corners[k].sum;
        };
        for(size_t i=0;i<staging.size();i+=stride) {
            auto& v=staging[i].source;
            if(v.material<20 || v.material>=32) continue;
            Vec a=v.pos,c=staging[i+1].source.pos,b=staging[i+2].source.pos,d=staging[i+(stride==4 ? 3 : 4)].source.pos;
            if(c.x<=a.x || c.z<=a.z) continue; // skirts
            float left=(a.y-d.y)/(c.z-a.z),right=(b.y-c.y)/(c.z-a.z);
            float top=(a.y-b.y)/(c.x-a.x),bottom=(d.y-c.y)/(c.x-a.x);
            auto add=[&](Vec p,float x,float z) {
                auto& s=corner(p);
                if(s.y<0) return;
                float u=p.x-key.x,v=p.z-key.z;
                if(u==0 || v==0 || u==key.width || v==key.width) {
                    int side=v==0 ? 0 : v==key.width ? 1 : u==0 ? 2 : 3;
                    float k=(side<2 ? u : v)/step;
                    int l=std::min(int(k),n-1);
                    auto a0=edges.side[side][l],a1=edges.side[side][l+1];
                    x=std::lerp(a0.x,a1.x,k-l);
                    z=std::lerp(a0.z,a1.z,k-l);
                    if(key.width==32 && soil && soil->regional() && (fine || !soil->tiles.empty())) {
                        auto cut=[&](float dx,float dz){
                            Vec q=p+Vec{dx,0,dz};
                            return soil->area.map->initialWear(q.x,q.z)+.001f*soil->sample(q).depth;
                        };
                        x+=5*(cut(.1f,0)-cut(-.1f,0));
                        z+=5*(cut(0,.1f)-cut(0,-.1f));
                    }
                    s={x,-1,z}; // already resolved
                } else s=s+Vec{x,1,z};
            };
            add(a,top,left); add(b,top,right); add(c,bottom,right); add(d,bottom,left);
        }
        // Vertical LOD skirts share their upper bank's horizontal coordinates.
        // Give them the same normal so visible slivers retain the snow cover.
        for(auto& v:staging) if(v.source.material>=20 && v.source.material<32 && v.normal.y>=0) {
            Vec s=corner(v.source.pos);
            if(s.y!=0) v.normal=infantry::unit({s.x,std::abs(s.y),s.z});
        }
    }
    // Pin lighting to the same centred survey slopes on both sides. This
    // is upload work only. Reconstruct the normal before interpolating it.
    static void bankNormal(Vec& n,Vec p,const SoilMap& bed,const Cliff& w) {
        if(p.x<w.x || p.x>w.x+w.width() || p.z<w.z || p.z>w.z+w.depth()) return;
        float edge=std::min({p.x-w.x,w.x+w.width()-p.x,p.z-w.z,w.z+w.depth()-p.z});
        if(edge>=1) return;
        auto read=[&](int x,int z){
            auto q=bed.detailAt(x,z);
            if(!q) {
                auto h=island::localNode;
                return infantry::unit({h(x-2,z)-h(x+2,z),4,h(x,z-2)-h(x,z+2)});
            }
            float a=q[1]-77,b=q[2]-77;
            return infantry::unit({a,std::max(1.f,44-std::abs(a)-std::abs(b)),b});
        };
        int x=int(std::floor(p.x*.5f))*2,z=int(std::floor(p.z*.5f))*2;
        float u=(p.x-x)*.5f,v=(p.z-z)*.5f;
        Vec bank=(read(x,z)*(1-u)+read(x+2,z)*u)*(1-v)+(read(x,z+2)*(1-u)+read(x+2,z+2)*u)*v;
        n=infantry::unit(bank*(1-edge)+n*edge);
    }
    void prepareBed(island::PatchKey key,const SoilMap& map,size_t wetStride=0) {
        // Retain the ordinary four-way ground blend underneath the rock.
        // Only intersecting pages need the extra attributes. Negative pattern.z
        // tags a mineral tint in place of the road gauge, after wear decoding.
        if(!key.layer && (!map.strata.empty() || !map.region.empty()) && key.width>0) {
            auto face=key.width==32 ? map.pageFace(key.x,key.z) : nullptr;
            int left=key.x+map.originX,top=key.z+map.originZ;
            bool overlap=!map.region.empty();
            for(int z=top;z<=top+key.width+255 && !overlap;z+=256)
                for(int x=left;x<=left+key.width+255 && !overlap;x+=256)
                    overlap=map.bedSample(std::min(x,left+key.width),std::min(z,top+key.width));
            if(overlap) for(size_t i=0;i<staging.size();++i) {
                auto& vertex=staging[i];
                auto& v=vertex.source;
                if(v.material<20 || v.material>=32 || v.colour.y<0) continue;
                // Preserve the water depth layout on live off-road ruts.
                // Never interpolate a mineral tint into a depth attribute.
                if(wetStride && i%wetStride==0 && std::any_of(staging.begin()+i,staging.begin()+i+wetStride,
                        [](const auto& p){return p.source.pattern.z>=2;})) {
                    i+=wetStride-1;
                    continue;
                }
                auto s=map.bedSample(int(v.pos.x+map.originX),int(v.pos.z+map.originZ));
                v.pattern.y=s ? float((s[2]-33)*16384+(s[3]-33)*128+s[4]-33) : 0.f;
                if(!s && !map.region.empty()) {
                    float x=v.pos.x+map.originX,z=v.pos.z+map.originZ;
                    auto sample=map.blend(x,z);
                    auto field=[&](int channel) {
                        return std::round(sample.sample([&](int i){return float(map.region[4*i+channel]-33);}));
                    };
                    float exposure=field(0);
                    v.pattern.y=exposure*16384+field(1)*128+field(2);
                    if(map.pages.side && vertex.normal.y>0 && exposure>0) {
                        auto q=map.pages.at(int(x)+map.half,int(z)+map.half);
                        if(q) {
                            float dx=q[2]-128,dz=q[3]-128;
                            Vec n=infantry::unit({dx,std::max(1.f,110-std::abs(dx)-std::abs(dz)),dz});
                            float weight=(exposure/89.f)*std::min(.8f,key.width/160.f);
                            vertex.normal=infantry::unit(vertex.normal*(1-weight)+n*weight);
                        }
                    }
                }
                if(face) bankNormal(vertex.normal,v.pos,map,*face);
                v.pattern.z=-1-map.bedTint;
                if(map.winter.y) v.pattern.x=map.loose(v.pos.x+map.originX,v.pos.z+map.originZ,{})-1;
                v.colour.x=map.bedStyle;
                // Use the baked, fine surface orientation on coarse pages.
                // Fine geometry retains its locally computed fracture normals.
                if(s && s[2]>33 && vertex.normal.y>0 && !map.bedDetails.empty()) {
                    if(auto q=map.detailAt(int(v.pos.x),int(v.pos.z))) {
                        float x=q[1]-77,z=q[2]-77;
                        Vec n=infantry::unit({x,std::max(1.f,44-std::abs(x)-std::abs(z)),z});
                        float weight=(s[2]-33)/89.f*(key.width>32 ? .82f : .26f);
                        vertex.normal=infantry::unit(vertex.normal*(1-weight)+n*weight);
                        if(map.cliff) bankNormal(vertex.normal,v.pos,map,*map.cliff);
                    }
                }
            }
        }
    }

    bool preparePage(island::PatchKey key,const island::Patch& page,const Soil* soil) {
        const auto& mesh=page.mesh;
        prepare(std::span<const Vertex>(mesh));
        if(page.face) {
            auto& bed=island::activeMap().plan.ground;
            auto single=bed.pageFace(key.x,key.z);
            const auto& wall=single ? *single : *bed.cliff;
            for(auto& v:staging) {
                v.normal=v.source.colour;
                bankNormal(v.normal,v.source.pos,bed,wall);
                v.source.colour={bed.bedStyle,.91f,.92f};
                if(bed.ranges.x>0) v.source.material=float(bed.columns[bed.rockColumn].finish());
                auto p=wall.local(v.source.pos);
                float x=v.source.pos.x+bed.originX,z=v.source.pos.z+bed.originZ;
                int k=std::clamp(int((p.z-wall.z)*.5f),0,wall.length/2-1);
                float f=(p.z-wall.z)*.5f-k;
                auto shade=[&](int i){
                    auto s=bed.bedSample(wall.x+bed.originX,wall.z+2*i+bed.originZ);
                    return s ? float(s[4]-33) : 0.f;
                };
                float rise=p.y-std::lerp(wall.toe[k],wall.toe[k+1],f);
                // Both meshes use the same survey masks at the join.
                float rim=saturate(std::min({rise,std::lerp(wall.crest[k],wall.crest[k+1],f)-p.y,
                                             p.z-wall.z,wall.z+wall.length-p.z})*.35f);
                auto s=bed.bedSample(int(std::round(x*.5f))*2,int(std::round(z*.5f))*2);
                float occlusion=std::lerp(shade(k),shade(k+1),f)*saturate(1-rise/4);
                int exposed=s ? int(std::lerp(float(s[2]-33),89.f,rim)+.5f) : 89;
                int loose=s ? int((s[3]-33)*(1-rim)+.5f) : 0;
                if(s) occlusion=std::lerp(float(s[4]-33),occlusion,rim);
                if(!s && !bed.region.empty() && rim<1) {
                    exposed=int(std::lerp(bed.field(x,z,0),89.f,rim)+.5f);
                    loose=int(bed.field(x,z,1)*(1-rim)+.5f);
                    occlusion=std::lerp(bed.field(x,z,2),occlusion,rim);
                }
                v.source.pattern.y=exposed*16384+loose*128+std::round(occlusion);
                v.source.pattern.z=-1-bed.bedTint;
                if(bed.winter.y) {
                    int i=std::clamp(int(std::round((p.z-wall.z)*wall.segments*.5f)),0,wall.columns);
                    float high=std::lerp(wall.crest[k],wall.crest[k+1],f);
                    int j=std::clamp(int(std::round(wall.rows*rise/(high-p.y+rise))),0,wall.rows);
                    // A chart blends into a steep planar bank at its rim.
                    // Only flatter ledges can catch extra snow there.
                    float catchment=saturate((v.normal.y-.15f)*1.55f);
                    if(single) {
                        float slope=(high+rise-p.y)/wall.run;
                        float bankUp=1/std::sqrt(1+slope*slope);
                        catchment=saturate((v.normal.y-bankUp)/(1-bankUp));
                        catchment*=catchment;
                    }
                    float shelf=catchment*wall.sky[j*(wall.columns+1)+i]/255.f;
                    float bank=bed.hold(x,z);
                    v.source.pattern.x=std::lerp(bank,shelf,rim)-1;
                }
            }
            if(mesh.size()>quadLimit*6) return false;
            // Reuse the shared ACD/CAB index order with full signed normals.
            for(size_t i=0,j=0;i<mesh.size();i+=6,j+=4) {
                auto b=staging[i+1];
                staging[j]=staging[i];
                staging[j+1]=staging[i+2];
                staging[j+2]=staging[i+5];
                staging[j+3]=b;
            }
            staging.resize(mesh.size()/6*4);
            return true;
        }
        // Regional fixtures have their own batches. Legacy populated pages
        // append the same panels to the terrain. Both use the same survey.
        if(!key.layer && !page.gridOnly && installed && installed->survey) {
            auto& map=*installed->survey;
            if(!map.plan.fixtures.boxes.empty() &&
               (!key.width || (!assets().regional && map.plan.populated && key.width<=2048)))
                shelter(map.landmarks,&map.sites,map.plan.fixtures.datum);
        }
        if(key.layer || !key.width) return false;
        if(!assets().regional && !page.gridOnly) {
            if(page.boundary && mesh.size()%6==0) smoothGround(key,*page.boundary,soil,6);
            prepareBed(key,island::activeMap().plan.ground);
            return false;
        }
        bool indexed=mesh.size()%6==0 && mesh.size()<=quadLimit*6;
        if(indexed) {
            for(size_t i=0,j=0;i<mesh.size();i+=6,j+=4) {
                staging[j]=staging[i];
                staging[j+1]=staging[i+1];
                staging[j+2]=staging[i+2];
                staging[j+3]=staging[i+4];
            }
            staging.resize(mesh.size()/6*4);
        }
        if(page.boundary && mesh.size()%6==0) smoothGround(key,*page.boundary,soil,indexed ? 4 : 6);
        // Reuse the existing pattern attribute on regional terrain. Send
        // retention once at page upload, never per pixel or weather tick.
        auto& map=island::activeMap().plan.ground;
        size_t wetStride=0;
        if(assets().regional && (key.width==32 || ((map.localSnow || map.routes.hasMargins) && key.width<=256))) {
            // Evaluate the road section once per quad. Use the signed
            // road coordinate in the shader even when both ends of a coarse
            // triangle lie in snowy verges on opposite sides of a track.
            size_t stride=indexed ? 4 : 6;
            if(staging.size()%stride) stride=1;
            if(!map.region.empty() && key.width==32 && soil && soil->weather.layout && soil->weather.layout->rutFill>0)
                wetStride=stride;
            for(size_t i=0;i<staging.size();i+=stride) {
                auto& first=staging[i].source;
                if(first.material<20 || first.material>=32) continue;
                // A regional bed supplies both geology and habitat snow in
                // prepareBed. Roads keep the route-specific attribute layout.
                if(!wetStride && first.colour.y>=0 && !map.region.empty()) continue;
                float road=0,gauge=0,drain=0;
                const RoadNetwork::Section* bank=nullptr;
                if(first.colour.y<0 && stride>1) {
                    Vec p=(first.pos+staging[i+1].source.pos)*.5f;
                    auto hit=map.routes.at(p.x+map.originX,p.z+map.originZ);
                    if(hit.span>=0) {
                        auto& section=map.routes.sections[map.routes.spans[hit.span].section];
                        // Positive values opt into wheel-only cover. Zero
                        // inherits habitat snow and negatives denote clearing.
                        road=section.rutSnow<1 ? 1+section.rutSnow : section.snow-1;
                        if(section.snowEdge>0 && section.snow<1) bank=&section;
                        drain=hit.drain;
                        if(section.rut) gauge=section.gauge/section.width;
                    }
                }
                for(size_t j=i;j<i+stride;++j) {
                    auto& v=staging[j].source;
                    v.pattern.x=map.loose(v.pos.x+map.originX,v.pos.z+map.originZ,{})-1;
                    v.pattern.y=road;
                    if(bank) {
                        // Pack edge offset and slush in the existing attribute.
                        // The vertex shader decodes before interpolation. No
                        // route lookup or wave evaluation on a weather change.
                        float shift=bank->snowOffset(v.pos.x+map.originX,v.pos.z+map.originZ);
                        float code=128+std::round(256*shift/bank->width);
                        v.pattern.y=512*(1+std::round(15*bank->slush))+code+.5f+.375f*road;
                    }
                    // Decode rut millimetres before interpolating colour.
                    // The gauge occupies [0,1). Integer bits carry drainage.
                    if(v.colour.x>=512) {
                        float groove=std::floor(v.colour.x/512);
                        v.colour.x-=512*groove;
                        float t=groove/16;
                        if(road>=1) v.pattern.x=std::lerp(v.pattern.x,road-2,t*t*(3-2*t));
                    }
                    float mm=std::floor(v.colour.x*.5f);
                    v.colour.x-=mm*2;
                    v.pattern.z=gauge+2*mm+512*std::round(32*drain);
                }
            }
        }
        prepareBed(key,map,wetStride);
        if(page.lake && assets().waterMotion!=WaterMotion::legacy) {
            // Only water patches use the spare pattern channels. The wave
            // vanishes at every page boundary so coarse neighbours agree.
            size_t stride=indexed ? 4 : 6;
            for(size_t i=0;i+stride<=staging.size();i+=stride) {
                auto& v=staging[i].source;
                if(v.material!=39 || v.colour.z<0) continue;
                for(size_t j=i;j<i+stride;++j) {
                    auto& q=staging[j].source;
                    if(!map.fetchRows.empty())
                        q.pattern.x=1.f+float(map.lakeFetch(q.pos.x+map.originX,q.pos.z+map.originZ));
                    if(key.width==32) {
                        float x=q.pos.x-key.x,z=q.pos.z-key.z;
                        q.pattern.y=saturate(.25f*std::min({x,z,32-x,32-z}));
                    }
                    // The preceding quad is the shared bed. Only unused
                    // natural ground channels can carry the signed wet line.
                    if(i<stride) continue;
                    auto& bed=staging[j-stride].source;
                    if(bed.material>=20 && bed.material<32 && bed.colour.y>=0 &&
                       bed.colour.x<=1.05f && bed.pattern.y==0 && bed.pattern.z==0 &&
                       bed.pos.x==q.pos.x && bed.pos.z==q.pos.z)
                        bed.pattern.y=.35f+q.colour.x;
                }
            }
        }
        return indexed;
    }
    // Landscape retains off-camera pages for sun shadows. Each lens and
    // cascade tests the actual mesh bounds independently before submission.
    struct PageBounds {
        Vec centre{},half{};
        float radius{};
        void measure(const Mesh& mesh,float vertical=0) {
            if(mesh.empty()) return;
            Vec lo=mesh.front().pos,hi=lo;
            for(auto& v:mesh) {
                lo.x=std::min(lo.x,v.pos.x); hi.x=std::max(hi.x,v.pos.x);
                lo.y=std::min(lo.y,v.pos.y); hi.y=std::max(hi.y,v.pos.y);
                lo.z=std::min(lo.z,v.pos.z); hi.z=std::max(hi.z,v.pos.z);
            }
            lo.y-=vertical; hi.y+=vertical;
            centre=(lo+hi)*.5f;
            half=(hi-lo)*.5f;
            radius=infantry::length(hi-lo)*.5f+.02f;
        }
        // Thin terrain pages have a much smaller vertical extent than
        // their bounding sphere. Project the box onto each frustum plane.
        bool visible(Vec eye,Vec forward,Vec right,float slope,float aspect) const {
            auto inside=[&](Vec plane) {
                float reach=std::abs(plane.x)*half.x+std::abs(plane.y)*half.y+std::abs(plane.z)*half.z;
                return infantry::dot(centre-eye,plane)>=-reach-.1f;
            };
            Vec up=infantry::cross(right,forward),x=forward*(slope*aspect),y=forward*slope;
            return inside(x+right) && inside(x-right) && inside(y+up) && inside(y-up);
        }
        template<class Map> bool inSun(Vec sx,Vec sy,const Map& m,float lift=0) const {
            // Bound the entire vertical displacement even between snow updates.
            auto extent=[&](Vec axis) {
                return std::abs(axis.x)*half.x+std::abs(axis.y)*(half.y+lift*.5f)+std::abs(axis.z)*half.z+.02f;
            };
            Vec c=centre+Vec{0,lift*.5f,0};
            return std::abs(infantry::dot(c,sx)-m[0])<=m[2]+extent(sx) &&
                   std::abs(infantry::dot(c,sy)-m[1])<=m[2]+extent(sy);
        }
    };
    static bool casts(island::PatchKey key,Vec at,int layer) {
        float size=key.width ? float(key.width) : float(island::edge);
        float range=(layer ? 256.f : 64.f)+size;
        return std::max(std::abs(key.x+size*.5f-at.x),std::abs(key.z+size*.5f-at.z))<=range;
    }
    static constexpr int resolution=1536;
    using Regions=std::array<std::array<float,4>,2>;
    struct ShadowRegion {
        Vec light,sx,sy;
        std::array<float,4> map{};
        explicit ShadowRegion(Vec d):light(d),sx(infantry::unit(infantry::cross({0,1,0},d))),sy(infantry::cross(d,sx)) {}
        bool covers(Vec point,float width,float height) const {
            return std::abs(infantry::dot(point,sx)-map[0])<=map[2]+width &&
                   std::abs(infantry::dot(point,sy)-map[1])<=map[2]+height;
        }
    };
    static std::array<ShadowRegion,2> shadowRegions(Vec at,Vec sun,Vec flare) {
        ShadowRegion primary(sun);
        std::array<ShadowRegion,2> layers{primary,flare.y>0 ? ShadowRegion(flare) : primary};
        // Quantise the depth origin as well for distant regions. Camera motion shifts each map by
        // integral light-space texels only, independent of yaw and FOV.
        for(int i=0;i<2;++i) {
            auto& r=layers[i];
            float radius=i && flare.y<=0 ? Lighting::farShadow : Lighting::nearShadow, step=2*radius/resolution;
            auto snap=[&](Vec axis){return step*std::round(infantry::dot(at,axis)/step);};
            r.map={snap(r.sx),snap(r.sy),radius,256*std::round(infantry::dot(at,r.light)/256)};
        }
        return layers;
    }
    static Regions regions(Vec at,Vec sun,Vec flare={}) {
        auto layers=shadowRegions(at,sun,flare);
        return {layers[0].map,layers[1].map};
    }
    // One immutable survey per scene for open-water reflections. Never
    // walk live entities or request terrain pages.
    static constexpr int reliefSide=512;
    std::array<float,4> lakeCoords{},lakeHeights{};
    std::vector<Byte> reflectionPixels() {
        if(!installed || !installed->survey || !assets().waterReflection) return {};
        auto& map=*installed->survey;
        auto& plan=map.plan;
        auto& bed=plan.ground;
        if(!plan.gridSide || !bed.side) return {};
        auto [low,high]=std::minmax_element(plan.grid.begin(),plan.grid.end());
        auto& profile=assets();
        float canopy=*std::max_element(profile.heights.begin(),profile.heights.end());
        float range=(*high-*low)+std::max(1.f,2.f*profile.scale*canopy);
        float step=2.f*plan.half/reliefSide;
        lakeCoords={float(plan.origin.x+plan.half),float(plan.origin.z+plan.half),
                    1.f/(2.f*plan.half),assets().waterReflection};
        lakeHeights={*low-map.roadLevel,range,step,1.f/reliefSide};
        std::vector<Byte> result(reliefSide*reliefSide*4);
        for(int j=0;j<reliefSide;++j) for(int i=0;i<reliefSide;++i) {
            float x=(i+.5f)*step-plan.half,z=(j+.5f)*step-plan.half;
            float h=island::gridHeight(plan,x,z);
            float cover=0,leaf=0;
            if(!bed.habitats.empty() && h>bed.level(x,z)) {
                auto& habitat=profile.habitats[bed.habitat(x,z)];
                cover=saturate(habitat.trees*profile.density);
                auto& mix=habitat.mix[3]>0 ? habitat.mix : profile.threshold;
                float birch=mix[2]-mix[1];
                leaf=profile.broadleaf==Broadleaf::autumn ? birch :
                     profile.broadleaf==Broadleaf::summer ? -birch : 0;
                float shape=.58f+.4f*(island::scatter(j*reliefSide+i)>>8)/16777216.f;
                float height=std::lerp(profile.heights[0],profile.heights[2],birch);
                h+=shape*habitat.scale*profile.scale*height*std::sqrt(cover);
            }
            // Two contiguous planes, two bytes per sample each. Filter
            // a single height, then fetch canopy colour only on a hit.
            int k=j*reliefSide+i;
            auto code=uint16_t(saturate((h-*low)/range)*65535+.5f);
            std::memcpy(result.data()+2*k,&code,sizeof code);
            auto crown=result.data()+2*(reliefSide*reliefSide+k);
            crown[0]=Byte(cover*255); crown[1]=Byte(saturate(.5f+.5f*leaf)*255+.5f);
        }
        return result;
    }
    static const SoilMap* photoBed() {
        if(!installed || !installed->survey) return nullptr;
        auto& bed=installed->survey->plan.ground;
        return bed.bedPixels.empty() ? nullptr : &bed;
    }
    static unsigned terrainLayers() {return photoBed() ? 13 : 12;}
    static unsigned terrainSize(size_t bytes) {
        for(unsigned n:{128,256,512,1024}) if(bytes==n*n*3*terrainLayers()) return n;
        throw std::runtime_error("Invalid terrain atlas dimensions");
    }
    static std::vector<Byte> terrainPixels() {
        std::ifstream file(assets().terrain,std::ios::binary);
        if(!file) file.open("../"+assets().terrain,std::ios::binary);
        file.seekg(0,std::ios::end);
        auto size=file.tellg();
        file.seekg(0);
        int side=128;
        while(side<1024 && size>side*side*3*11) side*=2;
        // Optional packed relief triplet after the eight photographic layers.
        bool packed=size==side*side*3*11;
        if(!packed && size!=side*side*3*8) throw std::runtime_error("Expected eight RGB layers and optionally three packed relief layers");
        std::vector<Byte> bytes(side*side*3*8);
        if(!file.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
            throw std::runtime_error("Missing or incomplete assets/terrain.rgb");
        // A paint mask across a five-metre repeat. Both edges
        // meet on the line centre. Pad the row to fit the shared atlas.
        std::vector<Byte> stripe(side*3);
        constexpr Byte edge[]={255,112,24};
        for(int x=0;x<3*side/128;++x) for(int channel=0;channel<3;++channel)
            stripe[x*3+channel]=stripe[(side-1-x)*3+channel]=edge[x*128/side];
        bytes.reserve(terrainLayers()*stripe.size()*side);
        for(int y=0;y<side;++y) bytes.insert(bytes.end(),stripe.begin(),stripe.end());
        if(packed) {
            auto offset=bytes.size();
            bytes.resize(offset+3*side*side*3);
            if(!file.read(reinterpret_cast<char*>(bytes.data()+offset),bytes.size()-offset))
                throw std::runtime_error("Incomplete snow, mud and gravel relief layers");
        } else
        // Proxy relief from existing CC0 photos. Wrap gradients before mip generation.
        for(int source:{0,5,4}) {
            auto sample=[&](int x,int y) {
                int i=((source*side+(y+side)%side)*side+(x+side)%side)*3;
                return (bytes[i]+2*bytes[i+1]+bytes[i+2])/4;
            };
            for(int y=0;y<side;++y) for(int x=0;x<side;++x) {
                int h=sample(x,y);
                int centre=source==0 ? 110 : source==5 ? 72 : 67;
                int sx=sample(x-1,y)-sample(x+1,y),sz=sample(x,y-1)-sample(x,y+1);
                bytes.push_back(Byte(std::clamp(128+sx,0,255)));
                bytes.push_back(Byte(std::clamp(128+sz,0,255)));
                bytes.push_back(Byte(std::clamp(128+3*(h-centre),0,255)));
            }
        }
        // The map's optional photo is expanded once during atlas upload.
        if(auto* bed=photoBed()) {
            for(int y=0;y<side;++y) for(int x=0;x<side;++x) {
                int i=((y*128/side)*128+x*128/side)*3;
                for(int k=0;k<3;++k) bytes.push_back(bed->bedPixels[i+k]);
            }
        }
        return bytes;
    }
};
} // namespace top::range
