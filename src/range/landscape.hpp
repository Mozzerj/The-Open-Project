// Presentation requests visible patches here for the primary and optic views.
// The immutable survey supplies heights. Near pages derive wear from Soil
// without writing traffic history to the reusable terrain cache.
#pragma once
#include "../engine/core/memory.hpp"
#include "meridia.hpp"
#include "soil.hpp"
#include "mesh.hpp"
#include "landmark_mesh.hpp"
#include "ground_cover.hpp"
#include "road_paint.hpp"
#include <bit>

namespace top::range::island {
struct PatchKey {
    int x,z,width;
    int layer=0; // 0 terrain, 1 rocks and logs, 2 grass and litter
    auto operator<=>(const PatchKey&) const=default;
};
inline constexpr unsigned patchSide=16,patchVertices=(patchSide*patchSide+4*patchSide)*6;
// Worker-built edge gradients let adjacent uploads agree even if only one
// page is resident. Traffic edits share these immutable base slopes.
struct Boundary {
    struct Slope { float x,z; };
    Slope side[4][patchSide+1]{};
};
struct Patch {
    std::shared_ptr<const Boundary> boundary{};
    std::shared_ptr<const Patch> fallback;
    std::array<std::shared_ptr<const Patch>,3> faces{};
    bool face{};
    Mesh mesh;
    bool measured{},gridOnly{},lake{};
    float error{},low=1e9f,high=-1e9f;
};
// One upload per unique page. Only split terrain needs a view tag.
// Shadows use the finer leaves and never draw an overlapping parent.
enum class ViewUse { shared, surround, lens };
struct Pages : std::map<PatchKey,std::shared_ptr<const Patch>> {
    std::map<PatchKey,ViewUse> split;
    ViewUse use(PatchKey key) const {
        auto it=split.find(key);
        return it==split.end() ? ViewUse::shared : it->second;
    }
};

// Keep skirts on fallback boundaries. Equal-resolution neighbours share
// world samples, including any wear on the seam.
inline unsigned drawSize(const Pages& pages,PatchKey key,const Patch& page,bool surround=false) {
    unsigned count=unsigned(page.mesh.size());
    auto [x,z,w,layer]=key;
    auto excluded=surround ? ViewUse::lens : ViewUse::surround;
    auto neighbour=[&](PatchKey p) {
        if(!pages.contains(p)) return false;
        return pages.use(p)!=excluded;
    };
    if(!layer && w>=32 && (assets().regional || page.gridOnly) && count>=patchVertices &&
       neighbour({x-w,z,w}) && neighbour({x+w,z,w}) &&
       neighbour({x,z-w,w}) && neighbour({x,z+w,w})) count-=4*patchSide*6;
    return count;
}

inline auto children(PatchKey p) {
    int w=p.width/2;
    return std::array<PatchKey,4>{{{p.x,p.z,w},{p.x+w,p.z,w},{p.x,p.z+w,w},{p.x+w,p.z+w,w}}};
}
// Only visual lattice samples go to disk. Physics always uses the source.
struct Lattice {
    float y[patchSide+1][patchSide+1]{};
    // Root lattices persist across processes. Store measured bounds by
    // value so a warm load cannot reuse an address from another session.
    float low{1},high{0};
    float error{};
    unsigned char finish[patchSide][patchSide]{};
};
// Surface IDs reuse the public atlas. Resolve profiles at fine resolution
// without widening a road to fill an entire distant mountainside.
inline int finishAt(const Plan& plan,int x,int z,int step) {
    if(plan.ground.side) return (step>16 ? plan.ground.baseAt(float(x),float(z)) :
                                plan.ground.at(float(x),float(z))).finish();
    if(!plan.populated) return 38;
    auto g=survey(plan,float(x),float(z));
    if(g.land.biome==Biome::ocean) return 28;
    if(step<=32 && (g.strip || g.deck)) return 31;
    if(step<=16 && (g.street || g.roadDistance<=std::max(plan.roadWidth*.5f,.71f*step))) return 21;
    if(g.waterDistance<0) return 39;
    auto c=plan.cover[int(g.land.biome)];
    if(c.field && ((int(std::floor(x/144.f))+int(std::floor(z/96.f)))&1)) return 28;
    return c.material;
}
inline Lattice samplePatch(PatchKey key) {
    Lattice grid;
    int step=key.width/patchSide;
    auto& plan=activeMap().plan;
    const auto& levels=plan.ground.bedLevels;
    if(!levels.empty() && key.width>=64 && key.width<=4096) {
        auto it=levels.find({key.x+plan.origin.x+plan.half,key.z+plan.origin.z+plan.half,key.width});
        if(it!=levels.end()) {
            grid.error=it->second.error;
            grid.low=it->second.low;
            grid.high=it->second.high;
        }
    }
    for(unsigned j=0;j<=patchSide;++j) for(unsigned i=0;i<=patchSide;++i) {
        int x=key.x+int(i)*step,z=key.z+int(j)*step;
        float h=grid.y[j][i]=localNode(x,z);
        if(i && j) {
            auto& plan=activeMap().plan;
            grid.finish[j-1][i-1]=static_cast<unsigned char>(
                finishAt(plan,x+plan.origin.x-step/2,z+plan.origin.z-step/2,step));
        }
        // Habitat surveys include road cuts and procedural relief beyond
        // the offline lattice. Keep their runtime residual as a lower bound.
        if((grid.low>grid.high || assets().regional) && step>2 && i && j) {
            float mid=localNode(x-step/2,z-step/2);
            grid.error=std::max(grid.error,std::abs(mid-(grid.y[j-1][i-1]+h)*.5f));
        }
    }
    return grid;
}
// Keep the cut and its replacement under one worker ticket. A coarse
// parent is always complete until all the children have arrived.
inline auto facePatch(const Cliff& wall,int stride,int pageZ) {
    auto face=std::make_shared<Patch>();
    face->face=true;
    int first=wall.singlePage ? 0 : std::max(0,pageZ-wall.z)/2*wall.segments;
    int last=wall.singlePage ? wall.columns : std::min(wall.length,pageZ+32-wall.z)/2*wall.segments;
    int width=(last-first)/stride,height=wall.rows/stride;
    face->mesh.reserve(6*width*height);
    auto vertex=[&](int i,int j){
        i+=first;
        auto a=wall.point(i,j);
        Vec along=wall.point(std::min(i+stride,wall.columns),j)-wall.point(std::max(i-stride,0),j);
        Vec up=wall.point(i,std::min(j+stride,wall.rows))-wall.point(i,std::max(j-stride,0));
        face->low=std::min(face->low,a.y);
        face->high=std::max(face->high,a.y);
        auto normal=infantry::unit(infantry::cross(along,up));
        // Roll the lighting into the two banks over the end courses.
        float edge=std::min(j,wall.rows-j)/float(wall.rows);
        if(edge<.15f) {
            int k=std::min(i/wall.segments,wall.length/2-1);
            const auto& bank=j<wall.rows/2 ? wall.toe : wall.crest;
            Vec slope=infantry::unit({-1,1,(bank[k]-bank[k+1])*.5f});
            normal=infantry::unit(normal+wall.rotate(slope)*(1-edge/.15f));
        }
        return Vertex{a,normal,27};
    };
    std::vector<Vertex> row(width+1);
    for(int i=0;i<=width;++i) row[i]=vertex(i*stride,0);
    for(int j=stride;j<=wall.rows;j+=stride) {
        auto left=vertex(0,j);
        for(int i=0;i<width;++i) {
            auto right=vertex((i+1)*stride,j);
            face->mesh.insert(face->mesh.end(),{row[i],row[i+1],right,row[i],right,left});
            row[i]=left;
            left=right;
        }
        row[width]=left;
    }
    return face;
}

inline std::shared_ptr<const Patch> compilePatch(PatchKey key,const Lattice& grid,bool replace=true) {
    auto page=std::make_shared<Patch>();
    page->error=grid.error;
    if(grid.low<=grid.high) {
        page->measured=true;
        page->low=grid.low-activeMap().roadLevel;
        page->high=grid.high-activeMap().roadLevel;
    }
    constexpr int n=patchSide;
    int step=key.width/n;
    Vec points[n+1][n+1];
    for(int j=0;j<=n;++j) for(int i=0;i<=n;++i) {
        float y=grid.y[j][i];
        points[j][i]={float(key.x+i*step),y,float(key.z+j*step)};
        page->low=std::min(page->low,y);
        page->high=std::max(page->high,y);
    }
    if(assets().regional || activeMap().plan.ground.pagedBed) {
        auto edges=std::make_shared<Boundary>();
        for(int side=0;side<4;++side) for(int k=0;k<=n;++k) {
            int i=side<2 ? k : (side-2)*n,j=side<2 ? side*n : k;
            auto height=[&](int u,int v){
                if(u>=0 && v>=0 && u<=n && v<=n) return grid.y[v][u];
                return localNode(key.x+u*step,key.z+v*step);
            };
            edges->side[side][k]={(height(i-1,j)-height(i+1,j))/(2*step),
                                  (height(i,j-1)-height(i,j+1))/(2*step)};
        }
        page->boundary=std::move(edges);
    }
    page->mesh.reserve((n*n+4*n)*6);
    auto& map=activeMap();
    auto quad=[&](Vec a,Vec b,Vec c,Vec d,int material){
        Vec tint=material==39 ? Vec{10.f,1.f,2.f} : Vec{.88f,.91f,.92f};
        if(map.plan.ground.side && material!=39) {
            const auto& ground=map.plan.ground;
            float x=(a.x+c.x)*.5f+map.plan.origin.x,z=(a.z+c.z)*.5f+map.plan.origin.z;
            const auto& base=ground.baseAt(x,z);
            // Keep contact thresholds out of the interpolated mineral layers.
            if(ground.ranges.x>0) material=base.finish();
            tint.x=base.brightness();
            // Interpolate signed distance across triangles so diagonal road
            // edges do not snap to the 2 m collision grid. No extra draw.
            auto route=ground.routes.at(x,z);
            if(step<=16 && route.span>=0) {
                auto& line=ground.routes.spans[route.span];
                auto& section=ground.routes.sections[line.section];
                float half=section.width*.5f;
                if(route.distance<=half+section.shoulder+4+step && (section.trunks>=0 || step<=std::max(2.f,section.width))) {
                    RoadPaint paint(ground.routes,route.span,x,z,float(step),int(ground.columns[section.centre].cover),
                                    int(ground.columns[section.edge].cover));
                    auto corner=[&](Vec v) {
                        float dx=v.x-(a.x+c.x)*.5f,dz=v.z-(a.z+c.z)*.5f;
                        paint.corner(dx,dz,tint.y,tint.z);
                        if(section.ditch>0) {
                            float bank=std::abs(paint.side+dx*paint.nx+dz*paint.nz)-half-section.shoulder;
                            float ditch=route.taper*std::max(0.f,1-std::abs(bank-2)*.5f);
                            tint.x=std::lerp(base.brightness(),ground.columns[section.bank].brightness(),ditch);
                        }
                        return Vertex{v,tint,float(base.finish())};
                    };
                    auto left=corner(a),right=corner(c);
                    page->mesh.insert(page->mesh.end(),{left,right,corner(b),left,corner(d),right});
                    return;
                }
                material=base.finish();
            }
            // Each transition quad carries four atlas indices and local UVs.
            // Keep road coordinates separate and leave uniform soil on one tap.
            if((assets().regional || ground.pagedBed) && c.x>a.x && c.z>a.z) {
                float pitch=2.f*ground.half/(ground.side-1);
                float u=std::floor(x/pitch)*pitch,v=std::floor(z/pitch)*pitch;
                auto& l=ground.baseAt(u,v);
                auto& r=ground.baseAt(u+pitch,v);
                auto& t=ground.baseAt(u,v+pitch);
                auto& h=ground.baseAt(u+pitch,v+pitch);
                if(step<=pitch && (l.cover!=r.cover || l.cover!=t.cover || l.cover!=h.cover ||
                   l.brightness()!=r.brightness() || l.brightness()!=t.brightness() || l.brightness()!=h.brightness())) {
                    int layers=int(l.cover)+16*int(r.cover)+256*int(t.cover)+4096*int(h.cover);
                    for(auto p:{a,c,b,a,d,c}) {
                        float i=std::clamp((p.x+map.plan.origin.x-u)/pitch,0.f,1.f);
                        float j=std::clamp((p.z+map.plan.origin.z-v)/pitch,0.f,1.f);
                        tint.x=std::lerp(std::lerp(l.brightness(),r.brightness(),i),
                                         std::lerp(t.brightness(),h.brightness(),i),j);
                        tint.y=2.125f+layers+i*.5f;
                        tint.z=j;
                        page->mesh.push_back({p,tint,float(material)});
                    }
                    return;
                }
            }
        }
        for(auto v:{a,c,b,a,d,c}) page->mesh.push_back({v,tint,float(material)});
    };
    auto wall=step==2 ? map.plan.ground.pageFace(key.x,key.z) : nullptr;
    if(!wall) wall=map.plan.ground.cliff.get();
    for(int j=0;j<n;++j) for(int i=0;i<n;++i) {
        Vec a=points[j][i],c=points[j+1][i+1];
        if(replace && step==2 && wall && wall->replaces(int(a.x),int(a.z))) {
            if(!page->faces[0]) {
                if(!wall->singlePage) page->fallback=compilePatch(key,grid,false);
                page->faces[0]=facePatch(*wall,1,key.z);
                page->faces[1]=facePatch(*wall,wall->run>2 ? 4 : 2,key.z);
                page->faces[2]=facePatch(*wall,8,key.z);
            }
            continue;
        }
        int material=grid.finish[j][i];
        Vec b=points[j][i+1],d=points[j+1][i];
        float cut=step==2 ? map.plan.ground.centreCut(int(a.x),int(a.z)) : 0.f;
        if(cut!=0 && material!=39) {
            Vec m=(a+c)*.5f+Vec{0,cut,0};
            Vec ab=(a+b)*.5f,bc=(b+c)*.5f,cd=(c+d)*.5f,da=(d+a)*.5f;
            quad(a,ab,m,da,material); quad(ab,b,bc,m,material);
            quad(m,bc,c,cd,material); quad(da,m,cd,d,material);
            page->low=std::min(page->low,m.y);
            page->high=std::max(page->high,m.y);
        } else quad(a,b,c,d,material==39 ? 27 : material);
        if(!map.plan.ground.environment.empty() && step<=64) {
            // Water shares the terrain diagonal. Signed depth is interpolated
            // across it so the visible margin follows the actual bank.
            auto& m=map.plan.ground;
            auto waterPoint=[&](Vec p) {
                float x=p.x+m.originX,z=p.z+m.originZ;
                float level=m.level(x,z)-map.roadLevel;
                float depth=level-p.y;
                p.y=level;
                auto bank=m.site(x,z);
                return Vertex{p,{depth,bank.open,float(m.baseAt(x,z).cover)},39};
            };
            auto u=waterPoint(a),v=waterPoint(b),w=waterPoint(c),t=waterPoint(d);
            if(std::max({u.colour.x,v.colour.x,w.colour.x,t.colour.x})>0) {
                // A dry node has no lake sample. Joining the edge to sea
                // level would create a vertical sawtooth on elevated lakes.
                // Extend the plane only underneath an already dry bank.
                float lake=std::max({u.pos.y,v.pos.y,w.pos.y,t.pos.y});
                auto bank=[&](Vertex& q,float terrain){
                    if(q.pos.y==-map.roadLevel && terrain>=lake){
                        q.pos.y=lake;
                        q.colour.x=lake-terrain;
                    }
                };
                bank(u,a.y); bank(v,b.y); bank(w,c.y); bank(t,d.y);
                page->lake=true;
                page->high=std::max(page->high,lake);
                page->mesh.insert(page->mesh.end(),{u,w,v,u,t,w});
            } else if(step<=4 && m.site(a.x+m.originX,a.z+m.originZ).wet>.22f) {
                auto pool=[&](Vec p){
                    int x=int(p.x)+m.originX,z=int(p.z)+m.originZ;
                    auto site=m.site(x,z);
                    float depth=-map.peat(x,z,m.blend(x,z),site.wet)*(1-m.routes.at(x,z).weight)-.055f;
                    p.y+=depth;
                    return Vertex{p,{depth,site.wet,-1},39};
                };
                u=pool(a); v=pool(b); w=pool(c); t=pool(d);
                if(std::max({u.colour.x,v.colour.x,w.colour.x,t.colour.x})>0)
                    page->mesh.insert(page->mesh.end(),{u,w,v,u,t,w});
            }
        } else if(!map.plan.ground.water.empty() || !map.plan.ground.highWater.empty()) {
            auto& m=map.plan.ground;
            float water=m.level(a.x+step*.5f+m.originX,a.z+step*.5f+m.originZ);
            if(water>0 && step<=32) {
                a.y=b.y=c.y=d.y=water-map.roadLevel;
                quad(a,b,c,d,39);
            }
        }
        if(material==39) {
            Vec rise{0,.8f,0};
            quad(a+rise,b+rise,c+rise,d+rise,39);
        }
    }
    float sea=-map.roadLevel;
    if((map.plan.ground.environment.empty() || step>64) && (map.plan.populated || map.plan.ground.side) && page->low<sea) {
        float x=float(key.x),z=float(key.z),w=float(key.width);
        quad({x,sea,z},{x+w,sea,z},{x+w,sea,z+w},{x,sea,z+w},39);
    }
    // Edge skirts cover differences while neighbours refine independently.
    auto skirt=[&](Vec a,Vec b){
        if(page->fallback && a.z==b.z) {
            auto& wall=*map.plan.ground.cliff;
            if(a.z>wall.z && a.z<wall.z+wall.length && std::min(a.x,b.x)>=wall.x &&
               std::max(a.x,b.x)<=wall.x+wall.run) b=a; // Preserve skirt index count.
        }
        Vec down{0,std::max(2.f,2*page->error+step),0};
        quad(a,b,b-down,a-down,31);
    };
    for(int i=0;i<n;++i) {
        skirt(points[0][i],points[0][i+1]);
        skirt(points[n][i+1],points[n][i]);
        skirt(points[i+1][0],points[i][0]);
        skirt(points[i][n],points[i+1][n]);
    }
    // Only complete terrain grids may omit their trailing skirts. Embedded
    // buildings have independent triangles and cannot use the quad index.
    page->gridOnly=map.plan.ground.pagedBed && !map.plan.populated;
    // A patch owns only centres inside its half-open bounds. Distant
    // stands share a crown and distant lots share a skyline per cell.
    if(key.width<=2048 && map.plan.populated && !assets().regional) {
        MeshBuilder out;
        out.mesh.swap(page->mesh);
        int lastX=0,lastZ=0;
        bool crown=false,building=false;
        map.landmarks.visit(float(key.x),float(key.z),float(key.x+key.width),float(key.z+key.width),
          [&](const Landmark& item){
            auto p=item.centre();
            if(key.width>=256) {
                int x=Landmarks::index(p.x),z=Landmarks::index(p.z);
                if(x!=lastX || z!=lastZ) {lastX=x; lastZ=z; crown=building=false;}
                if(item.form==Form::pine || item.form==Form::broad) {
                    if(crown || key.width>512) return;
                    crown=true;
                } else {
                    if(item.form==Form::rock || !item.solid() || (key.width>512 && building)) return;
                    building=true;
                }
            }
            drawLandmark(out,item,key.width,map.plan.fixtures);
            page->high=std::max(page->high,item.bounds.hi.y+2);
          });
        out.mesh.swap(page->mesh);
    }
    return page;
}

// Retain only the authored samples near the road. Traffic and camera
// changes cannot write into the immutable bed or the saved survey.
struct RoadCuts {
    struct Quad { float depth[9][9]{}; bool shaped{},wheelSnow{}; };
    std::vector<Quad> quads;
    int indices[16][16]{};
    void build(PatchKey key,const SoilMap& map) {
        // Reject a whole 32 m page if none of its road-index cells is occupied.
        float left=key.x+map.originX,top=key.z+map.originZ;
        bool found=false;
        for(int z=RoadNetwork::cell(top);z<=RoadNetwork::cell(top+31);++z)
            for(int x=RoadNetwork::cell(left);x<=RoadNetwork::cell(left+31);++x)
                found|=map.routes.buckets.contains(RoadNetwork::key(x,z));
        if(!found) return;
        for(int j=0;j<16;++j) for(int i=0;i<16;++i) {
            int x=key.x+2*i,z=key.z+2*j;
            auto hit=map.routes.at(x+1+map.originX,z+1+map.originZ);
            if(hit.span<0) continue;
            auto& s=map.routes.sections[map.routes.spans[hit.span].section];
            if(!s.rut || hit.distance>=s.width*.5f+1.42f) continue;
            auto& q=quads.emplace_back();
            q.wheelSnow=s.rutSnow<1;
            indices[j][i]=int(quads.size());
            for(int v=0;v<=8;++v) for(int u=0;u<=8;++u) {
                q.depth[v][u]=map.initialWear(x+u*.25f,z+v*.25f);
                q.shaped|=q.depth[v][u]!=0;
            }
        }
    }
};
// Re-tessellate touched 2 m quads only. Each source quad has six vertices.
// Preserve the ground diagonal, road coordinates and shared 10 cm boundary.
inline std::shared_ptr<const Patch> rutMesh(PatchKey key,std::shared_ptr<const Patch> base,const Soil& soil,bool detail=true,const RoadCuts* baked=nullptr,Vec focus={},float detailRadius=0) {
    uint16_t touched[16][16]{};
    bool any=false;
    // A normal on the seam also reads one 10 cm sample beyond the page.
    // Refine the adjacent half-metre cell when only that sample changed.
    for(int z=-8;z<=32;z+=8) for(int x=-8;x<=32;x+=8) {
        int k=soil.address({float(key.x+x),0,float(key.z+z)}).first;
        auto it=soil.tiles.find(k);
        if(it==soil.tiles.end()) continue;
        for(auto& [index,n]:it->second.nodes) {
            int u=x*10+index%80,v=z*10+index/80;
            if(u < -1 || v < -1 || u>321 || v>321) continue;
            u=std::clamp(u,0,320);
            v=std::clamp(v,0,320);
            // Mark both owners of boundary samples. An unrefined edge
            // therefore always lies on the original plane.
            for(int i=u/5-(u%5==0);i<=u/5;++i) for(int j=v/5-(v%5==0);j<=v/5;++j)
                if(i>=0 && i<64 && j>=0 && j<64) {
                    touched[j/4][i/4]|=uint16_t(1u<<((j%4)*4+i%4));
                    any=true;
                }
        }
    }
    // Reuse the sparse edit path for authored tracks. A 2 m quad can
    // overlap a track even if its centre lies just beyond the shoulder.
    auto& map=*soil.area.map;
    RoadCuts scratch;
    if(detail && map.routes.worn && !baked) scratch.build(key,map);
    const auto& profile=baked ? *baked : scratch;
    any|=!profile.quads.empty();
    if(!any) return base;
    auto page=std::make_shared<Patch>();
    page->boundary=base->boundary;
    page->lake=base->lake;
    page->mesh.reserve(base->mesh.size()+2400);
    page->error=base->error; page->low=base->low-1; page->high=base->high+.12f;
    for(size_t pos=0;pos<base->mesh.size();pos+=6) {
        auto* source=base->mesh.data()+pos;
        auto a=source[0],b=source[2],c=source[1],d=source[4];
        int x=int(a.pos.x)-key.x,z=int(a.pos.z)-key.z;
        if(a.material==39 || c.pos.x-a.pos.x!=2 || c.pos.z-a.pos.z!=2 ||
           x<0 || x>=32 || z<0 || z>=32 || (!touched[z/2][x/2] && !profile.indices[z/2][x/2])) {
            page->mesh.insert(page->mesh.end(),source,source+6);
            continue;
        }
        // Share the 9 x 9 authored samples across the 16 sub-quads.
        // Retain the original pair of triangles wherever all cuts are zero.
        int id=profile.indices[z/2][x/2];
        auto* road=id ? &profile.quads[id-1] : nullptr;
        bool roadOnly=!touched[z/2][x/2];
        if(roadOnly && !road->shaped) {
            page->mesh.insert(page->mesh.end(),source,source+6);
            continue;
        }
        auto sample=[&](float i,float j,bool* changedHeight=nullptr,bool interpolate=false) {
            Vertex q;
            float u=i*.05f,v=j*.05f;
            auto& edge=u>=v?b:d;
            auto blend=[&](Vec s,Vec t,Vec r){return s*(1-std::max(u,v))+t*std::abs(u-v)+r*std::min(u,v);};
            q.pos={a.pos.x+i*.1f,blend(a.pos,edge.pos,c.pos).y,a.pos.z+j*.1f};
            q.colour=blend(a.colour,edge.colour,c.colour);
            auto n=touched[z/2][x/2] ? soil.sample(q.pos) : SoilNode{};
            if(changedHeight) *changedHeight=n.depth!=0;
            float groove=0;
            if(road) {
                int k=int(i*.4f),l=int(j*.4f);
                groove=i==k*2.5f && j==l*2.5f ? road->depth[l][k] : map.initialWear(q.pos.x,q.pos.z);
            }
            // Added transition samples lie between authoritative 10 cm
            // nodes. Interpolate their bed rather than rounding to a node.
            float depression=interpolate ? soil.depression(q.pos.x,q.pos.z) : .001f*n.depth;
            q.pos.y-=groove+depression;
            // Multiply the remaining light once. Tint also carries moisture
            // and may be replaced by geology when preparing the page.
            float wear=.32f*n.wear();
            if(q.colour.y<0) wear+=(1-wear)*std::clamp(5.f*groove,-.09f,.48f);
            if(a.material>=20 && a.material<32) q.material=terrainMaterial(a.material,n.snow,wear);
            else {
                q.material=a.material+std::clamp(n.snow,0,900)*.001f;
                q.colour.x*=1-wear;
            }
            // SurfaceData separates water depth from the natural tint before upload.
            if(a.material>=20 && a.material<32 && soil.weather.layout && soil.weather.layout->rutFill>0)
                q.colour.x+=2*std::clamp(int(std::round(groove*1000))+n.depth,0,255);
            // Encode the authored cut separately from live compression.
            // Snowfall can cover old traffic without erasing the mineral bed.
            if(road && road->wheelSnow && groove>0)
                q.colour.x+=512*std::clamp(int(std::round(groove*1000))-2,0,16);
            return q;
        };
        float dx=a.pos.x+1-focus.x,dz=a.pos.z+1-focus.z;
        bool fine=road && detailRadius>0 && dx*dx+dz*dz<detailRadius*detailRadius;
        for(int by=0;by<4;++by) for(int bx=0;bx<4;++bx) {
            int steps=(touched[z/2][x/2] & (1u<<(by*4+bx))) ? 5 : road ? 2 : 1;
            if(roadOnly) {
                steps=1;
                for(int j=2*by;j<=2*by+2;++j) for(int i=2*bx;i<=2*bx+2;++i)
                    if(road->depth[j][i]!=0) steps=2;
            }
            // Refine only half-metre cells containing a cut or displaced
            // lip. Preserve the independent 10 cm live contact lattice.
            if(fine && steps==2) steps=4;
            // Live 10 cm and authored 25 cm grids are not nested. Insert
            // their common midpoint only on axes whose boundary needs it.
            // Keep every original collision sample and the indexed quad
            // format; do not refine unrelated cells or upload a new mesh type.
            bool transition=steps==5 && road;
            bool changedHeight[6][6];
            Vertex grid[7][7];
            for(int j=0;j<=steps;++j) for(int i=0;i<=steps;++i)
                grid[j][i]=sample(5*bx+i*5.f/steps,5*by+j*5.f/steps,transition ? &changedHeight[j][i] : nullptr);
            bool live[4]{},middle[2]{};
            if(transition) for(int side=0;side<4;++side) {
                // Reuse the live samples and the three cached authored
                // nodes. Neither edge test needs a new terrain query.
                for(int k=0;k<=5;++k)
                    live[side]|=side<2 ? changedHeight[side*5][k] : changedHeight[k][(side-2)*5];
                if(!live[side]) {
                    auto depth=[&](int k) {
                        return road->depth[2*by+(side<2 ? side*2 : k)][2*bx+(side<2 ? k : (side-2)*2)];
                    };
                    middle[side/2]|=std::abs(depth(1)-.5f*(depth(0)+depth(2)))>1e-6f;
                }
            }
            int nx=steps+int(middle[0]),nz=steps+int(middle[1]);
            auto coordinate=[&](int k,bool mid) {
                return mid ? (k<3 ? float(k) : k==3 ? 2.5f : float(k-1)) : k*5.f/steps;
            };
            if(nx!=steps || nz!=steps) {
                // Expand in reverse order so existing samples move in
                // place. Evaluate only the newly inserted row or column.
                for(int j=nz;j>=0;--j) for(int i=nx;i>=0;--i) {
                    if((middle[0] && i==3) || (middle[1] && j==3))
                        grid[j][i]=sample(5*bx+coordinate(i,middle[0]),5*by+coordinate(j,middle[1]),nullptr,true);
                    else grid[j][i]=grid[j-int(middle[1] && j>3)][i-int(middle[0] && i>3)];
                }
            }
            if(steps==4) {
                // Odd boundary vertices lie on the neighbouring coarse edges.
                for(int k:{1,3}) for(int end:{0,4}) {
                    grid[k][end].pos.y=.5f*(grid[k-1][end].pos.y+grid[k+1][end].pos.y);
                    grid[end][k].pos.y=.5f*(grid[end][k-1].pos.y+grid[end][k+1].pos.y);
                }
            }
            if(transition) for(int side=0;side<4;++side) {
                int count=side<2 ? nx : nz;
                bool mid=middle[side/2];
                auto vertex=[&](int k)->Vertex& {
                    return side<2 ? grid[side*nz][k] : grid[k][(side-2)*nx];
                };
                if(live[side]) {
                    // Both owners keep the 10 cm edge when it has live
                    // relief. An optional midpoint stays on that same line.
                    if(mid) vertex(3).pos.y=.5f*(vertex(2).pos.y+vertex(4).pos.y);
                    continue;
                }
                // No changed height on this edge: both owners must follow
                // the authored quarter-metre polyline. Never approximate a
                // live depth by snapping it to the road grid.
                float a=vertex(0).pos.y,c=vertex(count).pos.y;
                float b=mid ? vertex(3).pos.y : .5f*(a+c);
                for(int k=1;k<count;++k) {
                    float t=coordinate(k,mid)*.4f;
                    vertex(k).pos.y=t<=1 ? std::lerp(a,b,t) : std::lerp(b,c,t-1);
                }
            }
            for(int j=0;j<nz;++j) for(int i=0;i<nx;++i) {
                auto& row=grid[j]; auto& next=grid[j+1];
                page->mesh.insert(page->mesh.end(),{row[i],next[i+1],row[i+1],row[i],next[i],next[i+1]});
            }
        }
    }
    return page;
}

inline std::shared_ptr<const Patch> wornPatch(PatchKey key,std::shared_ptr<const Patch> base,const Soil& soil) {
    if(base->faces[0]) return base; // Immutable fault, irregular cell indices.
    if(soil.regional()) return rutMesh(key,base,soil);
    std::shared_ptr<Patch> copy;
    for(int j=0;j<16;++j) for(int i=0;i<16;++i) {
        Vec at{float(key.x+2*i+1),0,float(key.z+2*j+1)};
        if(!soil.area.column(at.x,at.z)) continue;
        float wear=soil.sample(at).wear();
        if(wear==0) continue;
        if(!copy) copy=std::make_shared<Patch>(*base);
        for(int k=0;k<6;++k) {
            auto& vertex=copy->mesh[(16*j+i)*6+k];
            if(vertex.material==23 && wear>.5f) vertex.material=24;
            if(vertex.material>=20 && vertex.material<32)
                vertex.material=terrainMaterial(vertex.material,0,.32f*wear);
            else vertex.colour.x*=1-.32f*wear;
        }
    }
    return copy ? copy : base;
}
class Landscape {
    using Job=std::shared_future<std::shared_ptr<const Patch>>;
    struct Entry { Job job; unsigned used; bool refined=false; uint64_t ticket{}; };
    uint64_t serial{},cancelled{};
    std::map<PatchKey,Entry> cache;
    struct Wear { unsigned revision; std::shared_ptr<const Patch> page; std::unique_ptr<RoadCuts> cuts{}; Vec focus{}; };
    std::map<PatchKey,Wear> traffic;
    std::vector<PatchKey> roots;
    struct Split {
        float cost;
        PatchKey parent;
        unsigned missing;
        auto operator<=>(const Split&) const=default;
    };
    Scratch<Split> requests;
    Pages visible,structures,detail;
    Understory closeCover;
    uint64_t coverVersion{};
    // Visit each square in row order. Only the first and last rows
    // need all columns. Interior rows visit the two ends.
    static int ringStride(int radius,int row) { return std::abs(row)==radius ? 1 : 2*radius; }
    void nearby(Vec eye) {
        float range=assets().detailRange;
        if(range<=0 || !activeMap().plan.ground.contains(eye.x,eye.z) ||
           std::abs(eye.y-standHeight(eye.x,eye.z))>range+16) {
            if(!closeCover.empty()) ++coverVersion;
            closeCover.clear();
            return;
        }
        auto distance=[&](int x,int z){return std::hypot(x+4-eye.x,z+4-eye.z);};
        coverVersion+=std::erase_if(closeCover,[&](const auto& row){
            return distance(row.first.first,row.first.second)>range+14;
        });
        int budget=5;
        int end=int(std::ceil(range/8))+1;
        int cx=int(std::floor(eye.x/8)),cz=int(std::floor(eye.z/8));
        for(int r=0;r<=end;++r) for(int j=-r;j<=r;++j) for(int i=-r;i<=r;i+=ringStride(r,j)) {
            int x=8*(cx+i),z=8*(cz+j);
            if(distance(x,z)>range+6 || closeCover.contains({x,z}) ||
               !activeMap().plan.ground.contains(x+4,z+4)) continue;
            if(!budget--) { ++pending; return; }
            ++coverVersion;
            closeCover.emplace(std::pair{x,z},scatterClumps(x,z));
        }
    }
    void cover(Vec eye) {
        nearby(eye);
        int cells=int(std::ceil(std::max(assets().coverRange,assets().rockRange)/64))+1;
        int x=Landmarks::index(eye.x),z=Landmarks::index(eye.z);
        int budget=12;
        for(int ring=0;ring<=cells;++ring)
            for(int j=z-ring;j<=z+ring;++j) for(int i=x-ring;i<=x+ring;i+=ringStride(ring,j-z)) {
                float u=i*64+32,v=j*64+32;
                if(!activeMap().plan.ground.contains(u,v)) continue;
                float distance=std::hypot(eye.x-u,eye.z-v);
                for(int layer:{1,2}) {
                    float limit=layer==1 ? assets().rockRange : assets().coverRange;
                    if(distance>limit+46) continue;
                    PatchKey key{i*64,j*64,64,layer};
                    auto it=detail.find(key);
                    if(it==detail.end()) {
                        if(!budget) {++pending;continue;}
                        --budget;
                        auto page=std::make_shared<Patch>();
                        page->mesh=floorDetail(i,j,layer==2);
                        it=detail.emplace(key,page).first;
                    }
                    if(!it->second->mesh.empty()) visible.emplace(key,it->second);
                }
            }
        std::erase_if(detail,[&](const auto& row){
            auto key=row.first;
            return std::hypot(key.x+32-eye.x,key.z+32-eye.z)>(key.layer==1 ? assets().rockRange : assets().coverRange)+80;
        });
    }
    Vec previous{};
    bool moving{};
    unsigned tick{},pending{},soilEpoch{},capacityDeferred{};
    size_t capacity{};
    Workers workers;
    // Carve out the pinned detailed sector before building the permanent
    // fallback. Roots cannot overlap the live road or its deformation.
    void seed(PatchKey p) {
        int endX=p.x+p.width,endZ=p.z+p.width;
        constexpr int r=koivu::radius;
        if(assets().regional || activeMap().plan.ground.pagedBed) {
            // Even coarse fallback across the map. Keep the root budget bounded.
            if(p.width>std::max(2048,activeMap().plan.half/8))
                for(auto child:children(p)) seed(child);
            else roots.push_back(p);
            return;
        }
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
        std::uint64_t version=plan.revision^0x54504c0000000008ull;
        if(assets().regional) {
            version^=assets().seed+1u;
            for(auto& rule:assets().habitats)
                for(float v:{rule.relief,rule.microRelief,rule.hummock,rule.spacing,rule.channel})
                    version=(version^std::bit_cast<std::uint32_t>(v))*1099511628211ull;
        }
        for(float v:{assets().channel,assets().streamWidth,assets().roadStart,assets().bend,
                     assets().secondary,assets().extension,assets().ditch,assets().rut})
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
            // Retire completed sample payloads in bounded batches during cold startup.
            std::vector<std::shared_future<Lattice>> jobs;
            for(size_t i=0;i<roots.size();) {
                jobs.clear();
                for(;jobs.size()<32 && i+jobs.size()<roots.size();) {
                    auto p=roots[i+jobs.size()];
                    jobs.push_back(workers.submit([p]{return samplePatch(p);}));
                }
                for(auto& job:jobs) samples[i++]=job.get();
            }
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
        auto batch=[&](float x,float z)->MeshBuilder& {
            return groups[{int(std::floor(x/edge))*edge,int(std::floor(z/edge))*edge,0}];
        };
        for(auto b:assets().blocks)
            batch(b.x,b.z).box(b.x,b.y-b.h/2,b.z,b.w,b.h,b.d,b.colour);
        auto& plan=activeMap().plan;
        auto terrain=surface();
        drawFixtures(plan.fixtures,[&](float x,float z){return terrain.ground(x,z);},batch);
        // Legacy populated cells already draw their entire landmark index.
        if(!plan.populated || assets().regional) for(auto& box:plan.fixtures.boxes) {
            auto p=box.centre();
            drawLandmark(batch(p.x,p.z),box,edge,plan.fixtures);
        }
        for(auto& [key,group]:groups) {
            auto p=std::make_shared<Patch>();
            p->mesh=std::move(group.mesh);
            structures.emplace(key,p);
        }
        seed({-plan.half-plan.origin.x,-plan.half-plan.origin.z,2*plan.half});
        warm(plan);
        // Warm only the coarse cover during loading. Never wait inside a frame.
        for(auto p:roots) cache.at(p).job.get();
        capacity=std::min<size_t>(1200,roots.size()+size_t(assets().landscapeBudget)*1024*1024/(patchVertices*sizeof(Vertex)));
    }
    template<class Stats> void sample(Stats& stats) {
        auto work=workers.load();
        stats.queuedBytes=work.bytes;
        stats.oldestJobMs=work.oldestMs;
        stats.cancelledJobs=cancelled;
        stats.residentPages=cache.size()+structures.size()+detail.size()+traffic.size();
        stats.residentPages+=closeCover.size();
        for(auto& row:closeCover) stats.visibleMeshBytes+=row.second.capacity()*sizeof(Clump);
        for(auto& row:traffic) if(auto& cuts=row.second.cuts)
            stats.visibleMeshBytes+=sizeof(RoadCuts)+cuts->quads.capacity()*sizeof(RoadCuts::Quad);
        stats.scratchBytes=requests.values.capacity()*sizeof(requests.values.front());
        // Visible shared pointers pin meshes through the draw. Count each page once.
        for(auto& [key,page]:visible) stats.visibleMeshBytes+=page->mesh.capacity()*sizeof(Vertex);
    }
    uint64_t coverRevision() const {return coverVersion;}
    const Understory& understory() const {return closeCover;}
    unsigned waiting() const { return pending; }
    unsigned deferredForCapacity() const { return capacityDeferred; }
    const Pages& update(Vec eye,Vec forward,Vec right,float aspect,float focal,float distance,float pixels,float zoom=1.f,const Soil* soil=nullptr,float surround=0) {
        visible.clear();
        visible.split.clear();
        if(!soil || soilEpoch!=soil->restoreEpoch) traffic.clear();
        soilEpoch=soil ? soil->restoreEpoch : 0;
        ++tick;
        pending=0;
        capacityDeferred=0;
        if(assets().regional) cover(eye);
        Vec ahead=moving ? (eye-previous)*12 : Vec{};
        if(infantry::length(ahead)>256) ahead={};
        auto eyeX=Axis::split(eye.x),eyeZ=Axis::split(eye.z);
        previous=eye;
        moving=true;
        for(auto& [key,page]:structures) {
            float dx=eye.x-(key.x+edge/2),dz=eye.z-(key.z+edge/2);
            if(!distance || std::hypot(dx,dz)<=distance+2*edge) visible.emplace(key,page);
        }
        // Publish complete sibling groups. Retain their parent while a
        // large batch becomes visible, without delaying authoritative edits.
        unsigned promotions=4;
        auto& wanted=requests.beginUse();
        unsigned missing=0,branches=0;
        float least=std::numeric_limits<float>::max();
        PatchKey victim{};
        const Vec up=infantry::cross(right,forward);
        const float horizontal=.62f*aspect,sidePad=std::hypot(1.f,horizontal);
        const float diagonal=std::hypot(.62f,horizontal)/zoom;
        int wallLevel=2,wallPages=0;
        auto visit=[&](auto&& self,PatchKey p,bool lensOnly=false)->void {
            auto& item=cache.at(p);
            item.used=tick;
            auto patch=item.job.get();
            float half=p.width*.5f;
            Vec d{relative(Axis::split(p.x+half),eyeX),(patch->low+patch->high)*.5f-eye.y,
                  relative(Axis::split(p.z+half),eyeZ)};
            float radius=half*1.415f+(patch->high-patch->low)*.5f;
            float depth=infantry::dot(d,forward);
            float range=std::max(1.f,infantry::length(d)-radius);
            // Distance to the nearest point on the measured page box.
            // Keep conservative sphere tests for visibility and shadows.
            if(patch->measured) {
                Vec gap{std::max(0.f,std::abs(d.x)-half),
                        std::max(0.f,std::abs(d.y)-(patch->high-patch->low)*.5f),
                        std::max(0.f,std::abs(d.z)-half)};
                range=std::max(1.f,infantry::length(gap));
            }
            // Retain nearby off-camera casters. Refine just the lens footprint
            // when PiP shares the scene with a wider view.
            if((distance>0 && range>distance) || (range>256 && (depth < -radius ||
               std::abs(infantry::dot(d,right))>depth*horizontal+radius*sidePad ||
               std::abs(infantry::dot(d,up))>depth*.62f+radius*1.18f))) return;
            float lateral=std::hypot(infantry::dot(d,right),infantry::dot(d,up));
            float lens=depth>0 && lateral<radius+depth*diagonal ? zoom : 1.f;
            float error=std::max(patch->error,p.width/256.f)*focal*lens/range;

            // Hysteresis prevents repeated switches around an LOD boundary.
            float threshold=item.refined ? .85f : 1.f;
            if(p.width>32 && (range*threshold<p.width || error>pixels*threshold)) {
                unsigned branch=++branches;
                // The four children have equal lattice costs. Rank complete
                // splits by screen error, favouring close contact and optics.
                float forecast=std::max(range*.5f,range-infantry::dot(d,ahead)/std::max(1.f,range+radius));
                float priority=std::max(error,pixels*p.width/range)*range/forecast;
                bool ready=true;
                unsigned absent=0,index=0;
                for(auto k:children(p)) {
                    auto it=cache.find(k);
                    if(it==cache.end()) {
                        ready=false;
                        absent|=1u<<index;
                        ++missing;
                    } else {
                        it->second.used=tick;
                        if(it->second.job.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
                            ready=false;
                            ++pending;
                        }
                    }
                    ++index;
                }
                if(absent) wanted.push_back({-priority,p,absent});
                if(ready && !item.refined && !promotions) {
                    ready=false;
                    ++pending;
                }
                if(ready) {
                    if(!item.refined) --promotions;
                    item.refined=true;
                    // Preserve a normal-resolution parent only when the
                    // additional refinement was requested by the optic.
                    if(!lensOnly && surround>0 && lens>surround && range*threshold>=p.width &&
                       error*surround<=pixels*threshold*lens) {
                        visible.emplace(p,patch);
                        visible.split.emplace(p,ViewUse::surround);
                        lensOnly=true;
                    }
                    for(auto child:children(p)) self(self,child,lensOnly);
                    // Only retire a leaf group. The parent is pinned and all
                    // four children stay valid for the current frame.
                    if(branch==branches && range>=p.width && priority<least) {
                        least=priority;
                        victim=p;
                    }
                    return;
                }
            }
            item.refined=false;
            if(p.width==32 && soil && soil->regional()) {
                unsigned version=soil->versionFor(p.x,p.z,32,8);
                bool nearRoad=soil->area.map->routes.worn && range<=assets().detailRange;
                if(version || nearRoad) {
                    auto& edit=traffic[p];
                    float radius=nearRoad ? assets().rutDetail : 0;
                    Vec focus=radius>0 ? Vec{4*std::floor(eye.x/4)+2,0,4*std::floor(eye.z/4)+2} : Vec{};
                    // A focus change cannot affect pages outside both footprints.
                    // Use the page corner as a stable sentinel beyond the radius.
                    if(radius>0 && (focus.x<p.x-radius || focus.x>p.x+32+radius ||
                                    focus.z<p.z-radius || focus.z>p.z+32+radius)) {
                        focus={float(p.x),0,float(p.z)};
                        radius=0;
                    }
                    bool moved=edit.cuts && !edit.cuts->quads.empty() && edit.focus!=focus;
                    if(!edit.page || edit.revision!=version || bool(edit.cuts)!=nearRoad || moved) {
                        edit.focus=focus;
                        if(!nearRoad) edit.cuts.reset();
                        else if(!edit.cuts) {
                            edit.cuts=std::make_unique<RoadCuts>();
                            edit.cuts->build(p,*soil->area.map);
                        }
                        edit.page=rutMesh(p,patch,*soil,nearRoad,edit.cuts.get(),focus,radius);
                        edit.revision=version;
                    }
                    patch=edit.page;
                } else traffic.erase(p);
            } else if(p.width==32 && soil && soil->area.map && soil->area.map->spacing()==2) {
                auto [tile,index]=soil->address({float(p.x+1),0,float(p.z+1)});
                // 32 m pages divide the aligned 160 m survey tiles.
                if(auto change=soil->changed.find(tile);tile>=soil->fineCount() && change!=soil->changed.end()) {
                    auto& edit=traffic[p];
                    if(!edit.page || edit.revision!=change->second.revision)
                        edit={change->second.revision,wornPatch(p,patch,*soil)};
                    patch=edit.page;
                }
            }
            if(patch->faces[0]) {
                auto& bed=activeMap().plan.ground;
                auto single=bed.pageFace(p.x,p.z);
                auto& wall=single ? *single : *bed.cliff;
                auto& faceBounds=*patch->faces[0];
                Vec gap{eye.x-std::clamp(eye.x,float(wall.x),float(wall.x+wall.width())),
                        eye.y-std::clamp(eye.y,faceBounds.low,faceBounds.high),
                        eye.z-std::clamp(eye.z,float(wall.z),float(wall.z+wall.depth()))};
                float distanceToWall=infantry::length(gap)/lens;
                int level=distanceToWall<wall.closeRange ? 0 : distanceToWall<wall.middleRange ? 1 : 2;
                if(single) {
                    PatchKey face{p.x,p.z,p.width,1};
                    visible.emplace(face,patch->faces[level]);
                    if(lensOnly) visible.split.emplace(face,ViewUse::lens);
                } else {
                    ++wallPages;
                    wallLevel=std::min(wallLevel,level);
                }
            }
            visible.emplace(p,patch);
            if(lensOnly) visible.split.emplace(p,ViewUse::lens);
        };
        for(auto p:roots) visit(visit,p);
        // A single LOD along the connected exposure keeps shared edges
        // identical. Retain uncut pages if a neighbour has not streamed yet.
        if(wallPages) {
            auto& w=*activeMap().plan.ground.cliff;
            int left=int(std::floor(w.x/32.f))*32,first=int(std::floor(w.z/32.f))*32;
            int end=w.z+w.length;
            bool ready=wallPages==(end-first+31)/32;
            for(int z=first;z<end;z+=32) {
                PatchKey owner{left,z,32},face{left,z,32,1};
                auto it=visible.find(owner);
                if(it==visible.end()) continue;
                auto& page=it->second;
                if(!ready) page=page->fallback;
                else {
                    visible.emplace(face,page->faces[wallLevel]);
                    if(visible.use(owner)==ViewUse::lens) visible.split.emplace(face,ViewUse::lens);
                }
            }
        }
        std::erase_if(traffic,[&](const auto& pair){return !visible.contains(pair.first);});
        if(cache.size()+16>capacity) {
            for(auto i=cache.begin();i!=cache.end();) {
                if(i->second.used!=tick && i->second.job.wait_for(std::chrono::seconds(0))==std::future_status::ready)
                    i=cache.erase(i);
                else ++i;
            }
        }
        // Include jobs made obsolete by a turn in the submission budget.
        unsigned outstanding=0;
        for(auto it=cache.begin();it!=cache.end();) {
            auto& item=it->second;
            if(item.job.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
                if(item.used!=tick && workers.cancel(item.ticket)) {
                    it=cache.erase(it);
                    ++cancelled;
                    continue;
                }
                ++outstanding;
            }
            ++it;
        }
        // Never scatter the last few cache entries among unrelated splits.
        // Replace at most one low-value group per update with a 25% margin.
        size_t limit=std::min<size_t>(16,wanted.size());
        std::partial_sort(wanted.begin(),wanted.begin()+limit,wanted.end());
        for(size_t i=0;i<limit;++i) {
            auto [cost,parent,mask]=wanted[i];
            unsigned count=std::popcount(mask);
            if(cache.size()+count>capacity) {
                if(!victim.width || -cost<=least*1.25f || outstanding+count>16) {
                    capacityDeferred=missing;
                    break;
                }
                for(auto key:children(victim)) cache.erase(key);
                cache.at(victim).refined=false;
                victim={};
            }
            if(outstanding+count>16) break;
            auto group=children(parent);
            for(unsigned j=0;j<4;++j) if(mask&(1u<<j)) {
                auto k=group[j];
                auto job=workers.submit([k]{return compilePatch(k,samplePatch(k));},++serial);
                if(job.valid()) cache.emplace(k,Entry{std::move(job),tick,false,serial});
                ++outstanding;
            }
        }
        pending+=missing-capacityDeferred;
        return visible;
    }
};
}
