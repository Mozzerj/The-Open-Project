// presentation.hpp uses this file to present engine frames through the Vulkan backend.
// It uses vulkan_frame.hpp to record and synchronise Vulkan frame work.
#pragma once
#include "vulkan_frame.hpp"
#include "vulkan_crowns.hpp"
#include <map>
#include <deque>

namespace top::range::gpu {
class Renderer : public FrameCommands, private SurfaceData {
    Params u;
    std::unique_ptr<CrownPass> crowns;
    Buffer fixedStore,treesStore;
    Buffer &fixed,&trees;
    std::array<Buffer,instanceGroups> locations;
    std::array<std::vector<Plant>,instanceGroups> lastPlants;
    // Persistent buffers preserve both colour and caster ordering. A moved
    // suffix must be re-sent when its offset changes.
    template<class T> size_t updateRange(Buffer& buffer,std::vector<T>& previous,std::span<const T> next,
                                         vk::BufferUsageFlags usage=vk::BufferUsageFlagBits::eVertexBuffer) {
        size_t begin=0,end=next.size();
        if(buffer.capacity>=next.size_bytes()) {
            auto equal=[&](size_t i){return std::memcmp(&previous[i],&next[i],sizeof(T))==0;};
            size_t common=std::min(previous.size(),end);
            while(begin<common && equal(begin)) ++begin;
            if(end==previous.size()) while(end>begin && equal(end-1)) --end;
        }
        if(end>begin) {
            resident(buffer,next.data()+begin,(end-begin)*sizeof(T),next.size_bytes(),begin*sizeof(T),usage);
            previous.resize(next.size());
            std::copy(next.begin()+begin,next.begin()+end,previous.begin()+begin);
        } else previous.resize(next.size());
        return (end-begin)*sizeof(T);
    }
    Buffer vapour,actors,local,sprites,bursts,fragments,portraitMesh,zero;
    std::vector<ParticleSprite> lastBursts,lastFragments,lastVapour;
    uint32_t vertices{},actorCount{};
    uint64_t revision{},skipped{};
    bool shedLamps{};
    unsigned meterVersion{};
    Image composite,menuDepth,menuText,frozen;
    bool baked{};
    Image meterImage,foliage,shadow,terrain,stone,blank,noise,curl,inventoryImage,cardImage,promptImage;
    Image mediumStore,weatherLight,weatherHalf,previousSky;
    Image* medium=&curl;
    Image lakeStore,lakeTrees;
    Image* lake=&blank;
    Image* lakeFoliage=&blank;
    std::array<vk::UniqueImageView,2> layers;
    Regions lastMaps{};
    std::array<Vec,2> lastSun{};
    Vec shadowEye{};
    std::array<bool,2> casterChanges{};
    std::array<std::array<int,2>,instanceGroups> casterCounts{};
    std::array<int,instanceGroups> casterStarts{};
    // Colour visibility can move the caster suffix without changing its
    // contents. Compare against the existing upload mirror before overwriting.
    void compareCasters(int active) {
        for(int i=0;i<instanceGroups;++i) {
            auto& g=groups[i];
            int start=casterStarts[i];
            for(int layer=0;layer<active;++layer) {
                int old=casterCounts[i][layer],n=g.casters[layer];
                if(old!=n || (n && !casterChanges[layer] &&
                   std::memcmp(lastPlants[i].data()+start,g.placements.data()+g.offset(layer),n*sizeof(Plant))))
                    casterChanges[layer]=true;
                start+=old;
            }
            casterStarts[i]=g.visible;
            casterCounts[i]=g.casters;
        }
    }
    SmokeGrid smoke;
    InventorySheet panel;
    PanelState panelState{};
    std::optional<InteractionPrompt> lastPrompt;
    int lastShots=-1;
    Score lastScore{};

    template<class V> void geometry(Buffer& b,std::span<const V> data) {
        prepare(data);
        b.upload(host,staging.data(),staging.size()*sizeof(LitVertex));
    }
    void immutable(Buffer& target,const Mesh& data,const RigidDraw* rigid=nullptr) {
        if(data.empty()) return;
        prepare(std::span<const Vertex>(data));
        if(&target==&fixed) staticShelter();
        if(&target==&trees) {
            // TreeBuilder emits ABC ACD. Keep the two flat normals on B
            // and D, the provoking vertices. Clumps can be arbitrary triangles.
            size_t write=0;
            for(int i=0;i<instanceGroups;++i) {
                auto& g=groups[i];
                size_t base=g.first;
                g.first=int(write);
                if(i<treeGroups && (g.count%6 || unsigned(g.count)>quadLimit*6))
                    throw std::runtime_error("Invalid tree quad mesh");
                for(int j=0;j<g.count;++j) {
                    if(i<treeGroups && (j%6==3 || j%6==4)) continue;
                    staging[write++]=staging[base+j];
                }
            }
            staging.resize(write);
        }
        if(rigid) for(size_t i=0;i<staging.size();++i) staging[i].source.pattern=rigid->pattern(i);
        using B=vk::BufferUsageFlagBits;
        auto bytes=staging.size()*sizeof(LitVertex);
        target.allocate(host,bytes,B::eVertexBuffer|B::eTransferDst,true);
        if(transferCount==transfers.size()) transfers.emplace_back();
        auto& source=transfers[transferCount++];
        source.upload(host,staging.data(),bytes,B::eTransferSrc);
        workStats.deviceCopies+=bytes;
        cmd.copyBuffer(*source.handle,*target.handle,vk::BufferCopy(0,0,bytes));
        vk::MemoryBarrier barrier(vk::AccessFlagBits::eTransferWrite,vk::AccessFlagBits::eVertexAttributeRead);
        cmd.pipelineBarrier(Stage::eTransfer,Stage::eVertexInput,{},barrier,nullptr,nullptr);
    }
    void paint(Image& image,uint32_t w,uint32_t h,const void* data) {
        if(image.extent.width!=w || image.extent.height!=h) image.create(host,rgba,w,h);
        upload(image,data,std::size_t(w)*h*4);
    }
    // Presentation constructs the primary first and releases it last. Its
    // uploads precede both slots on the same queue. Targets, pose buffers,
    // mutable weather history and descriptor sets remain per frame.
    Renderer& source;
    std::vector<Image> propTextures,jointImages,liveImages;
    Buffer propMesh,propIndex,propTransforms;
    std::array<vk::UniqueSampler,256> materialSamplers;
    void prepareSamplers() {
        using F=model::Filter;
        using A=vk::SamplerAddressMode;
        constexpr A wrap[]={A::eRepeat,A::eClampToEdge,A::eMirroredRepeat};
        for(unsigned key=1;key<modelSamplers.size();++key) if(modelSamplers[key]) {
            auto s=model::Sampler::fromKey(key);
            vk::SamplerCreateInfo info;
            info.addressModeU=wrap[unsigned(s.s)];
            info.addressModeV=wrap[unsigned(s.t)];
            info.magFilter=s.mag ? vk::Filter::eNearest : vk::Filter::eLinear;
            info.minFilter=(s.min==F::nearest || s.min==F::nearestMipNearest || s.min==F::nearestMipLinear)
                ? vk::Filter::eNearest : vk::Filter::eLinear;
            info.mipmapMode=(s.min==F::trilinear || s.min==F::nearestMipLinear)
                ? vk::SamplerMipmapMode::eLinear : vk::SamplerMipmapMode::eNearest;
            // Nearest mip with a positive sub-half clamp keeps level zero
            // while still allowing a distinct minification filter.
            info.maxLod=(s.min==F::nearest || s.min==F::linear) ? .25f : VK_LOD_CLAMP_NONE;
            materialSamplers[key]=d.createSamplerUnique(info);
        }
    }
    vk::Sampler sampling(unsigned id,uint8_t key) const {
        if(id==model::none) return {};
        return key ? *materialSamplers[key] : *pipes.linear;
    }
    void drawBatch(Pass pass,int mode,Buffer* mesh=nullptr,uint32_t count=3,uint32_t first=0,
                   Image* sheet=nullptr,uint32_t instances=1,Buffer* transforms=nullptr,uint32_t instanceStart=0,bool bind=true,bool indexed=false,Buffer* index=nullptr,Image* joints=nullptr,vk::Sampler sampler={}) {
        if(!count || !instances) return;
        u.mode=mode;
        // Never sample an active colour attachment, even in an unused shader branch.
        if(bind) pipes.bind(cmd,pass,u,{&shadow,sheet ? sheet : &source.blank,joints ? joints : &opaque,
                           &source.noise,source.medium,&source.curl,&source.terrain,
                           mode==18 ? &colour : mode==21 ? &weatherHalf :
                           mode==20 && u.volumeData[3][3]>1 ? &previousSky : pass==Pass::resolve ? &scene : &source.blank,
                           forest ? &source.foliage : &source.terrain,
                           source.stone.view ? &source.stone : &source.terrain,source.lake,source.lakeFoliage},sampler);
        std::array buffers={mesh ? *mesh->handle : *zero.handle,transforms ? *transforms->handle : pass==Pass::sprites ? *sprites.handle : *zero.handle};
        std::array<vk::DeviceSize,2> offsets{};
        cmd.bindVertexBuffers(0,buffers,offsets);
        counters.batch(count,instances);
        if(index) {
            cmd.bindIndexBuffer(*index->handle,0,vk::IndexType::eUint32);
            cmd.drawIndexed(count,instances,first,0,instanceStart);
        } else if(indexed) {
            cmd.bindIndexBuffer(mesh==&trees ? *treeIndex.handle : *quadIndex.handle,0,vk::IndexType::eUint16);
            cmd.drawIndexed(count,instances,0,int(first),instanceStart);
        } else cmd.draw(count,instances,first,instanceStart);
    }
    // Two colour-only passes keep the full-resolution scene depth intact.
    // The lens reuses the same targets after the primary has composited.
    void weatherLayers(vk::Rect2D area) {
        auto target=[&](Image& out,uint32_t w,uint32_t h) {
            if(out.extent.width!=w || out.extent.height!=h)
                out.create(host,hdr,w,h,Usage::eColorAttachment);
            beginPass({w,h},{},&out);
        };
        target(weatherLight,(size.width+23)/24,12*((size.height+23)/24));
        drawBatch(Pass::weather,19);
        endPass();
        weatherLight.change(cmd,read);
        target(weatherHalf,(size.width+1)/2,(size.height+1)/2);
        int x=area.offset.x,y=area.offset.y;
        if(x || y) cmd.setScissor(0,vk::Rect2D({x/2,y/2},
                      {(size.width-x+1)/2-x/2,(size.height-y+1)/2-y/2}));
        drawBatch(Pass::weather,20,nullptr,3,0,&weatherLight);
        endPass();
        weatherHalf.change(cmd,read);
    }
    struct Part { Buffer mesh; uint32_t count{}; };
    struct VehiclePart : Part { std::vector<Subset> paint; float radius{}; };
    std::vector<ActorSurface> actorSurfaces;
    struct Tile : Part { uint64_t generation{}; Vec centre{}; };
    struct GroupDraw { VehiclePart* part; uint32_t first,count; };
    std::vector<Tile> tiles;
    std::map<const Mesh*,VehiclePart> parts;
    std::vector<GroupDraw> batches;
    std::vector<ParticleSprite> poses,lastPoses;
    std::vector<const Mesh*> meshOrder;
    uint64_t rigidRevision{};
    Buffer transforms;
    unsigned modelVersion{};
    bool vehicle(const RenderFrame& f) {
        if(rigidRevision==f.rigidRevision && modelVersion==f.modelVersion && poses.size()==f.rigid.size()) return false;
        ScopeTime timer{workStats.rigid};
        rigidRevision=f.rigidRevision;
        if(modelVersion!=f.modelVersion) {
            parts.clear();
            meshOrder.clear();
            batches.clear();
            modelVersion=f.modelVersion;
        }
        // Keep draw order stable. Resolve mesh handles only on topology changes.
        bool rebuild=meshOrder.size()!=f.rigid.size();
        poses.resize(f.rigid.size());
        for(size_t i=0;i<f.rigid.size();++i) {
            auto& draw=f.rigid[i];
            rebuild=rebuild || meshOrder[i]!=draw.mesh;
            auto& p=draw.pose;
            poses[i]={p.o,p.x,p.y,p.z,{-1,0,0}};
        }
        if(rebuild) {
            batches.clear();
            meshOrder.clear();
            for(auto& draw:f.rigid) {
                auto& part=parts[draw.mesh];
                if(!part.count) {
                    immutable(part.mesh,*draw.mesh,&draw);
                    if(auto* surface=draw.surface) {
                        auto& images=source.vehicleImages.at(surface->asset);
                        for(auto span:surface->spans)
                            part.paint.push_back({span.first,span.count,images[span.material],span.material,
                                                  surface->asset->materials[span.material].sampler.key()});
                    }
                    part.count=uint32_t(draw.mesh->size());
                    for(const auto& v:*draw.mesh)
                        part.radius=std::max(part.radius,infantry::dot(v.pos,v.pos));
                    part.radius=std::sqrt(part.radius);
                }
                if(batches.empty() || batches.back().part!=&part)
                    batches.push_back({&part,uint32_t(meshOrder.size()),0});
                ++batches.back().count;
                meshOrder.push_back(draw.mesh);
            }
        }
        size_t sent=updateRange(transforms,lastPoses,std::span<const ParticleSprite>(poses));
        workStats.rigidBytes+=sent;
        return rebuild || sent;
    }
    bool ground(const RenderFrame& f) {
        ScopeTime timer{workStats.terrain};
        bool changed=tiles.size()!=f.soil.size();
        tiles.resize(f.soil.size());
        for(size_t i=0;i<tiles.size();++i) {
            auto& tile=tiles[i];
            auto& s=f.soil[i];
            if(tile.generation==s.generation) continue;
            geometry(tile.mesh,std::span<const infantry::BodyVertex>(s.mesh));
            tile.generation=s.generation;
            tile.count=uint32_t(s.mesh.size());
            auto p=s.mesh.front().pos;
            tile.centre={p.x+4,0,p.z+4};
            ++workStats.sections;
            workStats.soilBytes+=tile.count*sizeof(LitVertex);
            changed=true;
        }
        return changed;
    }
    struct DrawRegion {
        Vec centre;
        float radius;
        uint32_t start,count,coarse,lowCount;
    };
    std::vector<DrawRegion> regionsToDraw;
    // Each in-flight renderer owns its buffers. start() waits on that
    // renderer's fence before retiring pages or writing any replacement.
    Buffer quadIndex,treeIndex;
    struct Compact {
        infantry::BodyVertex source;
        int16_t x,z;
        static Compact pack(const LitVertex& v) {
            auto n=v.normal;
            float scale=1/(std::abs(n.x)+std::abs(n.y)+std::abs(n.z));
            auto encode=[&](float a,float b) {
                float f=n.y<0 ? std::copysign(1-std::abs(b)*scale,a) : a*scale;
                return int16_t(std::round(f*32767));
            };
            return {v.source,encode(n.x,n.z),encode(n.z,n.x)};
        }
    };
    static_assert(sizeof(Compact)==44);
    std::vector<Compact> packedGround;
    struct GridVertex { float y; Vec tint; float material; int16_t x,z; };
    static_assert(sizeof(GridVertex)==24);
    std::vector<GridVertex> gridStaging;
    struct PageBuffer { Four origin{}; bool ground{}; std::vector<Compact> previous; size_t payload{}; island::ViewUse use{}; PageBounds bounds; Buffer mesh; bool indexed{}; uint32_t count{},wide{}; std::weak_ptr<const island::Patch> source; };
    std::map<island::PatchKey,PageBuffer> scenery;
    // Keep page identity while retired. A weak reference cannot pin a
    // survey in CPU memory or alias a replacement with the same coordinates.
    struct Retired { island::PatchKey key; PageBuffer page; };
    std::deque<Retired> retired;
    vk::DeviceSize spareBytes{};
    bool sceneryChanged{};
    std::array<std::vector<PageBuffer*>,8> groundBands;
    void stream(const RenderFrame& f) {
        if(!f.scenery) {
            sceneryChanged=!scenery.empty();
            scenery.clear();
            return;
        }
        counters.pendingTiles=f.pending;
        sceneryChanged=scenery.size()!=f.scenery->size();
        auto budget=vk::DeviceSize(assets().landscapeBudget)*65536;
        for(auto it=scenery.begin();it!=scenery.end();) {
            if(f.scenery->contains(it->first)) { ++it; continue; }
            auto& mesh=it->second.mesh;
            if(mesh.capacity && mesh.capacity<=budget) {
                spareBytes+=mesh.capacity;
                retired.push_back({it->first,std::move(it->second)});
                while(retired.size()>128 || spareBytes>budget) {
                    spareBytes-=retired.front().page.mesh.capacity;
                    retired.pop_front();
                }
            }
            it=scenery.erase(it);
        }
        for(auto& [key,page]:*f.scenery) {
            auto [it,added]=scenery.try_emplace(key);
            if(added) {
                sceneryChanged=true;
                auto hit=std::find_if(retired.begin(),retired.end(),[&](auto& r){
                    return r.key==key && r.page.source.lock()==page;
                });
                if(hit!=retired.end()) {
                    spareBytes-=hit->page.mesh.capacity;
                    it->second=std::move(hit->page);
                    retired.erase(hit);
                    ++workStats.pageHits;
                    workStats.pageSaved+=it->second.payload;
                }
            }
            if(it->second.source.lock()!=page) {
                it->second.source=page;
                sceneryChanged=true;
                bool crests=page->lake && key.width==32 && assets().waterMotion!=WaterMotion::legacy;
                it->second.bounds.measure(page->mesh,crests ? assets().waveHeight : 0.f);
                it->second.indexed=preparePage(key,*page,f.marks);
                if(it->second.indexed && !quadIndex.capacity) {
                    auto indices=quadOrder(true);
                    quadIndex.upload(host,indices.data(),indices.size()*2,vk::BufferUsageFlagBits::eIndexBuffer);
                    counters.landscapeUpload+=indices.size()*2;
                }
                auto& tile=it->second;
                tile.ground=!key.layer && key.width && (assets().regional || page->gridOnly);
                if(tile.ground) {
                    packedGround.resize(staging.size());
                    std::transform(staging.begin(),staging.end(),packedGround.begin(),Compact::pack);
                }
                // Extra water quads, edits and packed road data require
                // explicit attributes. Never infer a grid from size alone.
                bool regular=tile.ground && page->boundary && tile.indexed &&
                     page->mesh.size()==island::patchVertices && key.width>32 &&
                     std::all_of(staging.begin(),staging.end(),[](auto& v){return v.source.pattern==Vec{};});
                tile.origin={};
                if(regular) {
                    tile.origin={float(key.x),float(key.z),float(key.width/island::patchSide),float(island::patchSide)};
                    gridStaging.clear();
                    for(auto& v:packedGround)
                        gridStaging.push_back({v.source.pos.y,v.source.colour,v.source.material,v.x,v.z});
                    workStats.gridSaved+=staging.size()*(sizeof(Compact)-sizeof(GridVertex));
                }
                auto bytes=staging.size()*(regular ? sizeof(GridVertex) : tile.ground ? sizeof(Compact) : sizeof(LitVertex));
                it->second.payload=bytes;
                if(added && spareBytes) {
                    auto size=(bytes+4095)&~size_t(4095);
                    auto free=std::find_if(retired.begin(),retired.end(),[&](auto& r){
                        return r.page.mesh.capacity==size && r.page.source.expired();
                    });
                    if(free!=retired.end()) {
                        spareBytes-=size;
                        it->second.mesh=std::move(free->page.mesh);
                        retired.erase(free);
                        ++workStats.terrainReuses;
                    }
                }
                // Retain a CPU comparison copy only on editable pages.
                // Variable topology and replacement allocations force new tails.
                if(tile.ground && key.width==32 && f.marks) {
                    auto sent=updateRange(tile.mesh,tile.previous,std::span<const Compact>(packedGround));
                    workStats.partialSaved+=bytes-sent;
                    counters.landscapeUpload+=sent;
                } else {
                    tile.previous.clear();
                    if(regular) resident(tile.mesh,gridStaging.data(),bytes,bytes);
                    else if(tile.ground) resident(tile.mesh,packedGround.data(),bytes,bytes);
                    else resident(tile.mesh,staging.data(),bytes,bytes);
                    counters.landscapeUpload+=bytes;
                }
            }
            auto use=f.scenery->use(key);
            sceneryChanged|=it->second.use!=use;
            it->second.use=use;
            it->second.count=island::drawSize(*f.scenery,key,*page);
            it->second.wide=f.scenery->split.empty() ? it->second.count : island::drawSize(*f.scenery,key,*page,true);
            ++counters.landscapeTiles;
            counters.landscapeBytes+=it->second.mesh.capacity;
        }
        counters.landscapeBytes+=quadIndex.capacity+spareBytes;
    }
    // Split regular 2 m ground into 64 m draws. Keep incomplete cells (road
    // cuts) at native resolution. Always retain every outer edge sample.
    void uploadGround(const Mesh& mesh) {
        std::map<std::pair<int,int>,Mesh> parts;
        Mesh packed;
        packed.reserve(mesh.size()+mesh.size()/3);
        for(size_t i=0;i<mesh.size();i+=3) {
            auto& a=mesh[i];
            if(a.material!=38) {
                packed.insert(packed.end(),mesh.begin()+i,mesh.begin()+i+3);
                continue;
            }
            auto& part=parts[{int(std::floor(a.pos.x/64)),int(std::floor(a.pos.z/64))}];
            part.insert(part.end(),mesh.begin()+i,mesh.begin()+i+3);
        }
        vertices=uint32_t(packed.size());
        for(auto& [key,part]:parts) {
            Vec centre{64.f*key.first+32,0,64.f*key.second+32};
            float radius=0;
            for(auto& v:part) {
                auto d=v.pos-centre;
                radius=std::max(radius,infantry::dot(d,d));
            }
            auto start=uint32_t(packed.size());
            packed.insert(packed.end(),part.begin(),part.end());
            auto coarse=uint32_t(packed.size());
            if(part.size()==32*32*6) {
                auto at=[&](int i,int j) {
                    int offset=(std::min(j,31)*32+std::min(i,31))*6;
                    return part[offset+(j==32 ? (i==32 ? 2 : 5) : (i==32 ? 1 : 0))];
                };
                for(int j=0;j<32;j+=2) for(int i=0;i<32;i+=2) {
                    auto a=at(i,j),b=at(i+2,j),c=at(i+2,j+2),d=at(i,j+2);
                    if(i && j && i<30 && j<30) {
                        packed.insert(packed.end(),{a,b,c,a,c,d});
                        continue;
                    }
                    auto mid=at(i+1,j+1);
                    auto side=[&](Vertex p,Vertex q,bool split,Vertex m) {
                        if(split) packed.insert(packed.end(),{p,m,mid,m,q,mid});
                        else packed.insert(packed.end(),{p,q,mid});
                    };
                    side(a,b,j==0,at(i+1,j));
                    side(b,c,i==30,at(i+2,j+1));
                    side(c,d,j==30,at(i+1,j+2));
                    side(d,a,i==0,at(i,j+1));
                }
            }
            regionsToDraw.push_back({centre,std::sqrt(radius),start,uint32_t(part.size()),
                                     coarse,uint32_t(packed.size())-coarse});
        }
        immutable(fixed,packed);
    }
    void world(Pass pass) {
        int mode=pass==Pass::shadow ? 0 : 1;
        bool lens=mode && u.lens.z>0;
        float slope=lens ? u.halfFovTan*(u.lens.z+2)/u.lens.y : u.halfFovTan;
        float ratio=lens ? 1.f : u.aspect;
        if(pass==Pass::solid) worldBegin();
        Vec sx{},sy{};
        if(!mode) {
            sx=infantry::unit(infantry::cross({0,1,0},u.sun));
            sy=infantry::cross(u.sun,sx);
        }
        // Reject only outside the light projection. Objects behind the
        // observer can still shade the visible scene.
        auto outside=[&](Vec p,float radius) {
            const auto& m=u.maps[u.layer];
            float reach=m[2]+radius+.02f;
            return std::abs(infantry::dot(p,sx)-m[0])>reach || std::abs(infantry::dot(p,sy)-m[1])>reach;
        };
        ShadowTally tally{counters};
        auto& shadowCost=workStats.shadows[mode ? 0 : u.layer];
        drawBatch(pass,mode,&fixed,vertices);
        if(!mode) tally.mark(shadowCost.structures);
        // Uniforms are constant through this pass. Only a texture or
        // joint page change needs another descriptor binding.
        Image *lastImage=nullptr,*lastJoints=nullptr;
        vk::Sampler lastSampler{};
        bool firstProp=true;
        auto fixedCount=unsigned(palettes.size());
        for(unsigned i=0;i<fixedCount+subjects.size();++i) {
            bool live=i>=fixedCount;
            unsigned id=i-fixedCount;
            auto p=source.props[live?fixedCount:i];
            auto& instance=live ? assets().wearer : assets().models[i];
            unsigned layers=model::dressed;
            if(live) {
                auto& wearer=subjects[id];
                p.at=wearer.joints.pelvis.o;
                layers=wearer.layers & ~(mode ? wearer.hidden : 0u);
            }
            if(mode && !inView(p.at-u.eye,u.forwardDir,u.rightDir,slope,ratio,p.radius)) continue;
            if(!mode && !live && palettes[i].rows.empty() && outside(p.at,p.radius)) continue;
            auto span=p.select(u.eye,slope,!mode);
            unsigned copies=1;
            if(live) while(id+copies<subjects.size() && (id+copies)%pageSize) {
                auto& next=subjects[id+copies];
                if(next.look!=subjects[id].look) break;
                if((next.layers & ~(mode ? next.hidden : 0u))!=layers) break;
                p.at=next.joints.pelvis.o;
                if(mode && !inView(p.at-u.eye,u.forwardDir,u.rightDir,slope,ratio,p.radius)) break;
                if(p.select(u.eye,slope,!mode).first!=span.first) break;
                ++copies;
            }
            source.drawLayers(span,instance,layers,[&](auto sub){
                auto* image=mode && sub.image!=model::none ? &source.propTextures[sub.image] : nullptr;
                auto* joints=live ? &liveImages[id/pageSize] : palettes[i].rows.empty() ? nullptr : &jointImages[i];
                auto sampler=source.sampling(image ? sub.image : model::none,sub.sampler);
                bool bind=firstProp || lastImage!=image || lastJoints!=joints || lastSampler!=sampler;
                drawBatch(pass,mode,&source.propMesh,sub.count,sub.first,image,copies,&source.propTransforms,
                          live ? fixedCount+id%pageSize : i,bind,false,&source.propIndex,joints,sampler);
                lastSampler=sampler;
                firstProp=false;
                lastImage=image;
                lastJoints=joints;
            },live ? &subjects[id].look : nullptr);
            i+=copies-1;
        }
        if(!mode) tally.mark(shadowCost.models);
        bool bindGround=!vertices || !source.props.empty();
        for(auto& region:regionsToDraw) {
            if(!mode && outside(region.centre,region.radius)) continue;
            Vec d=region.centre-u.eye;
            if(pass!=Pass::shadow && !inView(d,u.forwardDir,u.rightDir,slope,ratio,region.radius)) continue;
            float threshold=region.radius+175;
            bool coarse=pass!=Pass::shadow && region.lowCount && infantry::dot(d,d)>threshold*threshold;
            drawBatch(pass,mode,&fixed,coarse ? region.lowCount : region.count,
                      coarse ? region.coarse : region.start,nullptr,1,nullptr,0,bindGround);
            bindGround=false;
        }
        if(!mode) tally.mark(shadowCost.structures);
        // Coarse distance bands retain the page order inside each band.
        // Compact terrain pages share the same material palette.
        for(auto& band:groundBands) band.clear();
        for(auto& [key,buffer]:scenery) {
            if(pass==Pass::shadow) {
                if(buffer.use==island::ViewUse::surround || !casts(key,u.eye,u.maps[u.layer][2]==Lighting::farShadow) || !buffer.bounds.inSun(sx,sy,u.maps[u.layer],u.snowLift.y*u.snowLift.z)) continue;
            } else {
                if(buffer.use==(lens ? island::ViewUse::surround : island::ViewUse::lens)) continue;
                if(!buffer.bounds.visible(u.eye,u.forwardDir,u.rightDir,slope,ratio)) continue;
                counters.pageTriangles[key.width ? key.layer : 3]+=(lens ? buffer.count : buffer.wide)/3;
                if(buffer.ground) {
                    auto delta=buffer.bounds.centre-u.eye;
                    float front=infantry::dot(delta,u.forwardDir)-buffer.bounds.radius;
                    auto band=std::clamp(std::ilogb(std::max(front,32.f))-5,0,7);
                    groundBands[band].push_back(&buffer);
                    continue;
                }
            }
            if(buffer.ground) {
                groundBands[0].push_back(&buffer);
                continue;
            }
            drawBatch(pass,mode,&buffer.mesh,buffer.count,0,nullptr,1,nullptr,0,bindGround,buffer.indexed);
            bindGround=false;
        }
        bool bindTerrain=true;
        Pass current=pass;
        for(auto& band:groundBands) for(auto* tile:band) {
            bool regular=tile->origin[3]>0;
            Pass next=pass==Pass::shadow ? (regular ? Pass::gridDepth : Pass::groundDepth)
                                         : (regular ? Pass::gridColour : Pass::terrain);
            // All page formats use compatible descriptor and push layouts.
            if(!bindTerrain && next!=current)
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics,pipes.pipeline(next));
            if(regular) cmd.pushConstants(*pipes.layout,vk::ShaderStageFlagBits::eVertex,0,sizeof(Four),tile->origin.data());
            // Shadows skip the surround parent, so their skirts must use the fine neighbours too.
            drawBatch(next,mode,&tile->mesh,mode && !lens ? tile->wide : tile->count,0,nullptr,1,nullptr,0,bindTerrain,tile->indexed);
            current=next;
            bindTerrain=false;
        }
        if(pass==Pass::solid) {worldEnd();worldBegin();}
        if(!mode) tally.mark(shadowCost.pages);
        bool bindTrees=true;
        if(forest) for(int i=0;i<instanceGroups;++i) {
            auto& g=groups[i];
            int cascade=pass==Pass::shadow ? u.layer : u.lens.z>0 ? -2 : -1;
            if(cascade<0 && i>=treeGroups) counters.clumpTriangles+=uint64_t(g.count/3)*g.instances(cascade);
            if(!g.instances(cascade)) continue;
            drawBatch(pass==Pass::shadow ? Pass::branches : Pass::plants,mode,&trees,g.count,g.first,
                      nullptr,g.instances(cascade),&locations[i],g.offset(cascade),bindTrees,i<treeGroups);
            bindTrees=false;
        }
        if(crowns && pass==Pass::solid) {
            unsigned visible=lens ? diagnosticLens : diagnosticCrowns;
            counters.triangles+=uint64_t(visible)*(groups[cardStart].count/3);
            if(!lens) counters.trees+=int(visible);
        }
        if(crowns && pass==Pass::solid) for(auto& batch:crowns->batches) {
            if(!batch.count) continue;
            if(bindTrees) {
                u.mode=mode;
                pipes.bind(cmd,Pass::plants,u,{&shadow,&source.blank,&opaque,&source.noise,source.medium,
                           &source.curl,&source.terrain,&source.blank,&source.foliage,
                           source.stone.view ? &source.stone : &source.terrain,source.lake,source.lakeFoliage});
                bindTrees=false;
            }
            std::array buffers={*trees.handle,*batch.poses.handle};
            std::array<vk::DeviceSize,2> offsets{};
            cmd.bindVertexBuffers(0,buffers,offsets);
            cmd.bindIndexBuffer(*treeIndex.handle,0,vk::IndexType::eUint16);
            constexpr auto stride=sizeof(vk::DrawIndexedIndirectCommand);
            cmd.drawIndexedIndirect(*batch.commands.handle,lens ? batch.count*stride : 0,batch.count,stride);
            ++counters.calls;
        }
        if(!mode) tally.mark(shadowCost.plants);
        if(pass==Pass::solid) worldEnd();
        if(!mode || actorSurfaces.empty()) drawBatch(pass,mode,&actors,actorCount);
        else source.actorLayers(actorSurfaces,actorCount,[&](unsigned first,unsigned count,unsigned id,uint8_t key){
            drawBatch(pass,mode,&actors,count,first,id==model::none ? nullptr : &source.propTextures[id],
                      1,nullptr,0,true,false,nullptr,nullptr,source.sampling(id,key));
        });
        for(auto& b:batches) {
            if(!mode) {
                // Use the whole instanced batch if any pose could reach this
                // layer. The basis norm sum bounds even nonuniform scale.
                bool needed=false;
                for(unsigned j=b.first;j<b.first+b.count;++j) {
                    auto& q=poses[j];
                    float scale2=infantry::dot(q.variation,q.variation)+infantry::dot(q.velocity,q.velocity)+
                                 infantry::dot(q.extent,q.extent);
                    if(!outside(q.point,b.part->radius*std::sqrt(scale2))) {needed=true; break;}
                }
                if(!needed) continue;
            }
            if(!mode || b.part->paint.empty())
                drawBatch(pass,mode,&b.part->mesh,b.part->count,0,nullptr,b.count,&transforms,b.first);
            else for(auto& span:b.part->paint)
                drawBatch(pass,mode,&b.part->mesh,span.count,span.first,
                          span.image==model::none ? nullptr : &source.propTextures[span.image],b.count,&transforms,b.first,
                          true,false,nullptr,nullptr,source.sampling(span.image,span.sampler));
        }
        if(!mode) tally.mark(shadowCost.moving);
        bool firstTile=true;
        for(auto& tile:tiles) {
            // 8 m squares with the full soil displacement envelope.
            constexpr float radius=6.1f;
            if(pass==Pass::shadow) {
                auto m=u.maps[u.layer];
                if(std::abs(infantry::dot(tile.centre,sx)-m[0])>m[2]+radius ||
                   std::abs(infantry::dot(tile.centre,sy)-m[1])>m[2]+radius) continue;
            } else if(!inView(tile.centre-u.eye,u.forwardDir,u.rightDir,slope,ratio,radius)) continue;
            drawBatch(pass,mode,&tile.mesh,tile.count,0,nullptr,1,nullptr,0,firstTile);
            firstTile=false;
        }
        if(!mode) tally.mark(shadowCost.soil);
    }
    void sunlight(const RenderFrame& f,bool rigidMoved,int active) {
        bool shared=f.lighting.sharedShadows();
        auto maps=regions(u.eye,u.sun,shared ? u.nightCaster : Vec{});
        std::array<Vec,2> lights{u.sun,active<2 ? Vec{} : shared ? u.nightCaster : u.sun};
        bool changed=actorCount!=f.actors.size() || (actorCount && revision!=f.actorRevision);
        if(changed) {
            actorCount=uint32_t(f.actors.size());
            revision=f.actorRevision;
            actorSurfaces.assign(f.actorSurfaces.begin(),f.actorSurfaces.end());
            geometry(actors,f.actors);
        }
        changed|=rigidMoved || skinChanged;
        changed|=ground(f);
        for(int i=0;i<2;++i) u.maps[i]=maps[i];
        mark();
        // Night shading samples neither cascade until a light takes over.
        // Invalidate the remembered direction so returning light sees new poses.
        if(!active) {
            lastSun={};
            if(shadow.layout!=read) shadow.change(cmd,read);
            mark(); mark();
            return;
        }
        std::array<bool,2> dirty{};
        for(int i=0;i<active;++i) {
            int band=shared ? 0 : i;
            dirty[i]=changed || casterChanges[i] || sceneryChanged || lastSun[i]!=lights[i] || maps[i]!=lastMaps[i];
            // Terrain caster cutoffs use the unsnapped eye.
            if(!dirty[i] && shadowEye!=u.eye)
                for(auto& [key,page]:scenery) if(page.use!=island::ViewUse::surround &&
                    casts(key,shadowEye,band)!=casts(key,u.eye,band)) {dirty[i]=true;break;}
        }
        shadowEye=u.eye;
        lastSun=lights;
        if(!dirty[0] && !dirty[1]) { mark(); mark(); return; }
        lastMaps=maps;
        shadow.change(cmd,depthTarget);
        for(int i=0;i<2;++i) {
            if(!dirty[i]) {mark();continue;}
            ++workStats.shadowLayers;
            u.layer=i;
            u.sun=lights[i];
            beginPass({resolution,resolution},*layers[i]);
            world(Pass::shadow);
            endPass();
            mark();
        }
        shadow.change(cmd,read);
    }
    void lights(const EffectFrame& fx) {
        LightBatch batch(fx.lights);
        if(fx.lights.size()>batch.position.size()) ++skipped;
        u.lightCount=batch.count;
        std::copy(batch.position.begin(),batch.position.end(),u.ignition);
        std::copy(batch.tint.begin(),batch.tint.end(),u.lightTint);
    }
    void textures() {
        auto pixels=rgbaPixels(terrainPixels());
        auto side=terrainSize(pixels.size()/4*3);
        terrain.create(host,rgba,side,side,Usage::eTransferSrc,terrainLayers(),std::bit_width(side));
        upload(terrain,pixels.data(),pixels.size());
        if(auto bed=photoBed();bed && bed->scanSize && host.physical.getFeatures().textureCompressionBC) {
            stone.create(host,Format::eBc3UnormBlock,bed->scanSize,bed->scanSize,{},2,std::bit_width(bed->scanSize));
            upload(stone,bed->scan.data(),bed->scan.size(),true);
        }
        if(forest) {
            auto maps=treePixels();
            foliage.create(host,rgba,treeSize,treeSize,{},treeLayers,treeLevels);
            upload(foliage,maps.data(),maps.size(),true);
        }
        uint32_t white=~0u;
        paint(blank,1,1,&white);
        if(auto field=reflectionPixels();!field.empty()) {
            constexpr auto flags=vk::FormatFeatureFlagBits::eSampledImageFilterLinear |
                                 vk::FormatFeatureFlagBits::eTransferDst;
            auto fmt=Format::eR16Unorm;
            if((host.physical.getFormatProperties(fmt).optimalTilingFeatures&flags)!=flags) {
                // Use the same bytes with explicit interpolation on devices
                // lacking filtered R16. A negative texel size selects it.
                fmt=Format::eR8G8Unorm;
                lakeHeights[3]=-lakeHeights[3];
            }
            lakeStore.create(host,fmt,reliefSide,reliefSide);
            lakeTrees.create(host,Format::eR8G8Unorm,reliefSide,reliefSide);
            upload(lakeStore,field.data(),field.size()/2);
            upload(lakeTrees,field.data()+field.size()/2,field.size()/2);
            lakeFoliage=&lakeTrees;
            lake=&lakeStore;
        }
        auto randomField=[&](Image& image,uint32_t seed,int side,int z,int channels) {
            std::vector<Byte> field(side*side*z*channels);
            for(auto& b:field) { seed=seed*1664525u+1013904223u; b=Byte(seed>>24); }
            image.create(host,channels==2 ? Format::eR8G8Unorm : rgba,side,side,{},1,1,z);
            upload(image,field.data(),field.size());
        };
        randomField(noise,8617,128,1,2);
        randomField(curl,13591,32,32,4);
        // In-flight renderers share the immutable profile field. Only
        // the small, view-dependent lighting and integration targets vary.
        if(auto& field=assets().volume.field;field && !field->empty()) {
            mediumStore.create(host,rgba,VolumeProfile::side,VolumeProfile::side,{},1,1,VolumeProfile::levels);
            upload(mediumStore,field->data(),field->size());
            medium=&mediumStore;
        }
    }
public:
    Renderer(Device* h,const Mesh& mesh,Forest plants={},Renderer* shared=nullptr):FrameCommands(*h),
        fixed(shared ? shared->fixed : fixedStore),trees(shared ? shared->trees : treesStore),source(shared ? shared->source : *this) {
        start();
        prepareSkins();
        jointImages.resize(palettes.size());
        for(unsigned i=0;i<palettes.size();i++) if(!palettes[i].rows.empty())
            jointImages[i].create(host,Format::eR32G32B32A32Sfloat,3,uint32_t(palettes[i].rows.size()));
        if(!shared) registerVehicles();
        if(!shared && (!assets().models.empty() || assets().wearer.asset || !propImages.empty())) {
            std::vector<LitVertex> v;
            std::vector<unsigned> ix;
            packProps(v,ix);
            prepareSamplers();
            propTextures.resize(propImages.size());
            using Feature=vk::FormatFeatureFlagBits;
            constexpr auto srgb=Format::eR8G8B8A8Srgb;
            constexpr auto required=Feature::eBlitSrc|Feature::eBlitDst|Feature::eSampledImageFilterLinear;
            bool blit=(host.physical.getFormatProperties(srgb).optimalTilingFeatures&required)==required;
            for(unsigned i=0;i<propImages.size();i++) {
                ModelPixels pixels(*propImages[i]);
                if(!blit) pixels.buildLevels();
                propTextures[i].create(host,srgb,pixels.width,pixels.height,
                                       blit ? vk::ImageUsageFlags(Usage::eTransferSrc) : vk::ImageUsageFlags{},
                                       1,std::bit_width(std::max(pixels.width,pixels.height)));
                upload(propTextures[i],pixels.rgba.data(),pixels.rgba.size(),!blit);
            }
            propImages.clear();
            if(!v.empty()) propMesh.upload(host,v.data(),v.size()*sizeof(LitVertex));
            if(!ix.empty()) propIndex.upload(host,ix.data(),ix.size()*sizeof(unsigned),vk::BufferUsageFlagBits::eIndexBuffer);
            if(!propPoses.empty()) propTransforms.upload(host,propPoses.data(),propPoses.size()*sizeof(ParticleSprite));
        }
        vertices=uint32_t(mesh.size());
        shedLamps=hasShedLamps(mesh);
        if(shared) {
            vertices=shared->vertices;
            regionsToDraw=shared->regionsToDraw;
            forest=shared->forest;
            rocks=shared->rocks;
            clusters=shared->clusters;
            canopy=shared->canopy;
            groups=shared->groups;
        } else {
            if(!mesh.empty() && mesh.front().material==38) uploadGround(mesh);
            else immutable(fixed,mesh);
            if(plants) immutable(trees,prototypes(plants));
        }
        if(forest) {
            unsigned count=0;
            for(int i=0;i<treeGroups;++i) count=std::max(count,unsigned(groups[i].count));
            std::vector<uint16_t> indices;
            indices.reserve(count);
            for(unsigned i=0;indices.size()<count;i+=4)
                for(unsigned k:{1,2,0,3,0,2}) indices.push_back(uint16_t(i+k));
            treeIndex.upload(host,indices.data(),indices.size()*2,vk::BufferUsageFlagBits::eIndexBuffer);
        }
        std::array<float,16> zeros{};
        zero.upload(host,zeros.data(),sizeof(zeros));
        shadow.create(host,depth,resolution,resolution,Usage::eDepthStencilAttachment,2);
        for(uint32_t i=0;i<2;++i)
            layers[i]=d.createImageViewUnique({{},*shadow.handle,vk::ImageViewType::e2D,depth,{},{Aspect::eDepth,0,1,i,1}});
        if(shared) {
            lakeCoords=source.lakeCoords;
            lakeHeights=source.lakeHeights;
        } else textures();
        submit();
        for(auto pass:{Pass::shadow,Pass::sky,Pass::solid,Pass::fragments,Pass::sprites,Pass::resolve,Pass::overlay})
            pipes.pipeline(pass);
        if(assets().volume.enabled) {
            pipes.pipeline(Pass::weather);
            pipes.pipeline(Pass::smoke);
        }
        if(assets().regional || (installed && installed->survey && installed->survey->plan.ground.pagedBed)) {
            pipes.pipeline(Pass::terrain);
            pipes.pipeline(Pass::groundDepth);
            pipes.pipeline(Pass::gridDepth);
            pipes.pipeline(Pass::gridColour);
            if(!host.offscreen) for(auto pass:{Pass::smoke,Pass::flash,Pass::portrait}) pipes.pipeline(pass);
        }
        if(forest && assets().regional && host.indirect) {
            crowns=std::make_unique<CrownPass>(pipes);
            indirectCrowns=true;
        }
        if(forest) { pipes.pipeline(Pass::branches); pipes.pipeline(Pass::plants); }
        // Drop the large one-time transfer sources before play starts.
        wait();
        transfers.clear();
        staging.clear();
        staging.shrink_to_fit();
    }
    ~Renderer() { if(pending) (void)vkDeviceWaitIdle(d); }
    uint64_t omittedLightFrames() const { return skipped; }
    void draw(const RenderFrame& f,int width,int height,bool fixedPreview=false) {
        if(width<=0 || height<=0) return;
        // Prepare CPU lists while the preceding submission owns GPU buffers.
        // No descriptor, transfer, or mapped write may precede start's fence.
        if(recording) submit();
        counters={};
        auto oldView=lastView;
        std::array<std::span<const Plant>,instanceGroups> pendingPlants{};
        auto collect=[&](int i,const Plant* data,size_t bytes){
            pendingPlants[i]=std::span(data,bytes/sizeof(Plant));
        };
        vegetation(f,float(width)/height,collect);
        start();
        animate(f.characters,[&](unsigned page,unsigned w,unsigned h,const void* data){
            if(page>=liveImages.size()) liveImages.resize(page+1);
            auto& image=liveImages[page];
            if(image.extent.height!=h) image.create(host,Format::eR32G32B32A32Sfloat,w,h);
            upload(image,data,size_t(w)*h*16);
        });
        for(unsigned i=0;i<palettes.size();i++) {
            auto& p=palettes[i];
            if(p.evaluate(double(f.animationTick)*.01)) {
                skinChanged=true;
                upload(jointImages[i],p.rows.data(),p.rows.size()*sizeof(model::Rows));
            }
        }
        // Large modded surveys must never truncate plants to a device limit.
        if(crowns && std::any_of(farRoots.begin(),farRoots.end(),[&](auto& v){return v.size()>64*crowns->maxBatches;})) {
            crowns.reset();
            indirectCrowns=false;
            pendingPlants={};
            counters={};
            lastView.reset();
            vegetation(f,float(width)/height,collect);
        }
        targets(width,height);
        const auto& p=f.player;
        auto& gun=f.gun;
        u=Params{};
        u.lakeCoords=lakeCoords;
        u.lakeHeights=lakeHeights;
        u.shedLamps=shedLamps;
        u.woodland=forest!=nullptr;
        u.airProfile=f.airProfile();
        auto weather=f.volumeUniforms();
        weather[3][3]=skyHistory.update(f,width,height,u.airProfile);
        if(weather[3][3]>1) std::swap(weatherHalf,previousSky);
        std::copy(weather.begin(),weather.end(),u.volumeData);
        stream(f);
        u.eye=p.renderEye();
        u.sun=f.lighting.caster();
        int active=shadowLayers(f.lighting,u.sun);
        casterChanges={};
        if(lastView!=oldView || coverChanged) compareCasters(active);
        for(int i=0;i<instanceGroups;++i) if(!pendingPlants[i].empty()) {
            auto sent=updateRange(locations[i],lastPlants[i],pendingPlants[i]);
            auto saved=pendingPlants[i].size_bytes()-sent;
            counters.instanceBytes-=saved;
            workStats.plantSaved+=saved;
        }
        bool project=crowns && projectionChanged;
        if(project) for(unsigned i=0;i<farRoots.size();++i) {
            auto& b=crowns->batches[i];
            std::span<const Root> roots(farRoots[i]);
            auto sent=updateRange(b.input,b.last,roots,vk::BufferUsageFlagBits::eStorageBuffer);
            counters.instanceBytes+=sent;
            workStats.plantSaved+=roots.size_bytes()-sent;
        }
        bool rigidMoved=vehicle(f);
        u.rightDir=p.earAxis();
        u.forwardDir=p.gaze();
        u.aspect=float(width)/height;
        const auto& moon=f.lighting.moon;
        u.lunar={moon.direction.x,moon.direction.y,moon.direction.z,moon.light};
        u.phaseSun={moon.toSun.x,moon.toSun.y,moon.toSun.z,moon.disc};
        u.nightCaster=f.lighting.nightCaster;
        u.sceneExposure=f.lighting.exposure;
        u.waves=f.lighting.waves;
        u.lakeMotion=f.lighting.lakeMotion;
        u.weatherMap=f.lighting.weatherMap;
        u.grassMotion=f.lighting.grassMotion;
        u.foliageSnow=f.lighting.foliageSnow();
        u.snowLift=f.marks && f.marks->area.map ? f.marks->area.map->winter : Vec{};
        if(auto bed=photoBed()) {
            u.scanRange=bed->scanRange;
            if(!source.stone.view) u.scanRange.x=0; // Packed atlas still uses the authored fade.
            u.scanSteps=bed->scanSteps;
            u.scanSnow=bed->scanSnow;
            u.stoneProfile=bed->stone;
            u.stoneRanges=bed->ranges;
        } else u.scanRange=u.scanSteps=u.scanSnow=u.stoneProfile=u.stoneRanges={};
        u.reliefDepth=assets().reliefDepth;
        u.wetLook=assets().wetLook;
        u.grainStrength=assets().grainStrength;
        u.rutFill=f.marks && f.marks->weather.layout ? f.marks->weather.layout->rutFill : 0;
        auto canopySample=reflectedCanopy(f);
        for(int n=0;n<128;++n) u.canopySky[n/4][n%4]=canopySample[n];
        for(size_t i=0;i<f.lighting.seasons.size();++i) {
            u.seasonData[i]=f.lighting.seasons[i];
        }
        static_assert(sizeof(u.lampData)/sizeof(u.lampData[0])==Headlamps::capacity*3);
        u.lampCount=f.lamps.count;
        for(int i=0;i<3*u.lampCount;++i) {
            auto v=f.lamps.vectors[i];
            u.lampData[i]={v[0],v[1],v[2],v[3]};
        }
        u.hitCount=f.score.count;
        for(int i=0;i<u.hitCount;++i) {
            auto v=f.score.hits[i];
            u.hits[i]={v.x,v.y,v.z,0};
        }
        u.muzzleFlash=gun.flash;
        u.muzzleDepth=gun.fittings.muzzle()+.02f;
        u.lowReady=p.lowered;
        u.deviation={p.shoulderSide(),std::tan(p.physical.sway(p.supported)),0};
        u.pose={p.aim,p.kick,std::sin(3.14159265f*gun.reload)};
        u.status={assets().exactAmmo?float(gun.ammo):-1.f,float(gun.reserve),gun.fittings.reflex ? 1.f:0.f};
        lights(f.fx);
        u.hotZone=f.fx.hot;
        u.heatTime=f.fx.clock*.01f;
        if(f.fx.soft) smoke.prepare(f,float(width)/height);
        bool volume=f.fx.soft && !smoke.cells.empty();
        if(volume) {
            updateRange(vapour,lastVapour,std::span<const ParticleSprite>(smoke.cells));
            u.flow=f.fx.flow;
        }
        auto& fx=(f.fx.soft) ? smoke.sprites : f.fx.particles;
        sprites.upload(host,fx.data(),fx.size()*sizeof(ParticleSprite));
        if(!f.fx.debris.empty()) updateRange(fragments,lastFragments,std::span<const ParticleSprite>(f.fx.debris));
        if(!f.fx.bursts.empty() || !f.fx.debris.empty()) {
            if(!f.fx.bursts.empty()) updateRange(bursts,lastBursts,std::span<const ParticleSprite>(f.fx.bursts));
            u.burstTime=f.fx.clock;
            auto spec=f.fx.burstParameters();
            std::copy(spec.begin(),spec.end(),u.burstData);
        }
        // Include late smoke, debris and burst writes in the same transfer
        // barrier as terrain and foliage, before any consumer is recorded.
        publishCopies();
        if(project) crowns->prepare(host,cmd,*this);
        sunlight(f,rigidMoved,active);
        if(u.nightCaster.y>0 || moon.light>0) u.sun=f.lighting.sunlight();
        u.daylight=f.lighting.daylight(u.sun.y);
        // Only an explicitly immutable preview may retain the opaque HDR
        // pass and depth test between frames. Moving tracks take the full path.
        if(!fixedPreview) baked=false;
        if(fixedPreview && (frozen.extent.width!=size.width || frozen.extent.height!=size.height)) {
            frozen.create(host,hdr,size.width,size.height,Usage::eColorAttachment|Usage::eTransferSrc);
            baked=false;
        }
        if(!baked) beginPass(size,*z.view,fixedPreview ? &frozen : &scene);
        auto view=[&](float zoom,float radius){
            float clip=radius>0 ? radius : p.observing && zoom==Player::zoom ? .5f*std::min(width,height) : 0.f;
            u.lens={width*.5f,height*.5f,radius};
            u.halfFovTan=.62f/zoom;
            // Keep the full viewport and use the same padded rectangle
            // for every pass, including depth fetches by soft particles.
            vk::Rect2D area({},size);
            if(clip>0) {
                int x=std::max(0,int(width*.5f-clip)-1);
                int y=std::max(0,int(height*.5f-clip)-1);
                area=vk::Rect2D({x,y},{uint32_t(width-2*x),uint32_t(height-2*y)});
            }
            if(!baked) {
                if(clip>0) cmd.setScissor(0,area);
                drawBatch(Pass::sky,2);
                world(Pass::solid);
            }
            if(fixedPreview) {
                endPass();
                if(!baked) frozen.change(cmd,src);
                baked=true;
                scene.change(cmd,dst);
                vk::ImageSubresourceLayers plane(Aspect::eColor,0,0,1);
                cmd.copyImage(*frozen.handle,src,*scene.handle,dst,vk::ImageCopy(plane,{},plane,{},scene.extent));
                beginPass(size,*z.view,&scene,false);
                if(clip>0) cmd.setScissor(0,area);
            }
            auto impacts=uint32_t(f.fx.debris.size());
            if(impacts) drawBatch(Pass::fragments,6,nullptr,12*assets().emitters.impacts.chips,0,nullptr,impacts,&fragments);
            bool plume=volume && smoke.visible(p,zoom,u.aspect);
            bool atmosphere=assets().volume.enabled;
            unsigned timing=radius>0 ? 3 : 0;
            if(worldTimer) std::fill_n(volumeEnds.begin()+timing,3,0);
            if(atmosphere || smoke.needsDepth(f.fx,plume)) {
                // Only PiP masks heat distortion to the lens interior.
                volumeMark();
                copyDepth(radius<=0 && f.fx.hot[3]>0 ? vk::Rect2D({},size) : area);
                volumeEnds[timing]=volumeMark();
                if(atmosphere) {
                    u.lens.z=clip;
                    weatherLayers(area);
                }
                beginPass(size,*z.view,&scene,false);
                if(clip>0) cmd.setScissor(0,area);
                if(atmosphere) {
                    drawBatch(Pass::smoke,21,nullptr,3,0,&weatherLight);
                    u.lens.z=radius;
                    volumeEnds[timing+1]=volumeMark();
                }
            }
            if(plume) {
                drawBatch(Pass::smoke,10,nullptr,6,0,nullptr,uint32_t(smoke.cells.size()),&vapour);
                volumeEnds[timing+2]=volumeMark();
            }
            drawBatch(Pass::sprites,6,nullptr,6,0,nullptr,uint32_t(fx.size()));
            if(impacts) drawBatch(Pass::sprites,6,nullptr,6*assets().emitters.impacts.clouds,EffectFrame::cloudStart,nullptr,impacts,&fragments);
            if(!f.fx.bursts.empty())
                drawBatch(Pass::sprites,6,nullptr,6*assets().emitters.sparkCount,0,nullptr,uint32_t(f.fx.bursts.size()),&bursts);
            if(clip>0) cmd.setScissor(0,vk::Rect2D({},size));
        };
        float diameter=float(std::min(width,height));
        if(p.observing && f.pip) opticDepth(diameter*.40f,true);
        if(!p.observing || f.pip) view(p.viewScale(),0);
        if(p.observing) {
            if(f.pip) {
                // Local sleeves are drawn after the optic and expect a clean exterior.
                if(f.local.empty()) opticDepth(diameter*.40f,false);
                else clearDepth();
            }
            view(Player::zoom,f.pip ? diameter*.40f : 0);
        }
        mark();
        bool armed=p.armed && !p.occupied() && !p.crossing.active() && !p.pulling();
        if(!f.local.empty()) {
            geometry(local,f.local);
            drawBatch(Pass::solid,4,&local,f.lowerCount);
            if(armed) clearDepth();
            drawBatch(Pass::solid,4,&local,uint32_t(f.local.size())-f.lowerCount,f.lowerCount);
        }
        if(armed && !p.turned() && gun.flash) drawBatch(Pass::flash,7,nullptr,6);
        endPass();
        mark();
        scene.change(cmd,read);
        beginPass(size,*z.view,&colour,true,fixedPreview);
        drawBatch(Pass::resolve,16);
        if(p.observing) {
            u.instrument={f.bearing,f.distance,diameter};
            drawBatch(Pass::resolve,3);
        }
        if(armed && !p.turned()) drawBatch(Pass::resolve,5);
        if(f.review) {
            if(lastShots!=gun.shots || lastScore!=f.score) {
                Card card(f.score,gun.shots);
                auto bytes=rgbaPixels(card.pixels);
                paint(cardImage,card.width,card.height,bytes.data());
                lastScore=f.score;
                lastShots=gun.shots;
                beginPass(size,*z.view,&colour,false);
            }
            drawBatch(Pass::resolve,8,nullptr,3,0,&cardImage);
        }
    }
    void finishPreview(bool releaseUploads=false) {
        if(recording) submit();
        wait();
        if(releaseUploads) {transfers.clear(); transferCount=0;}
    }
    // Composite a cached native-resolution label sheet over the last resolved
    // world image. UI-only changes never resubmit scenery or read pixels back.
    std::vector<Byte> captureMenu(int width,int height) { return capture(width,height,&composite); }
    void menu(int width,int height,const Byte* labels) {
        if(!recording) start();
        endPass();
        uint32_t w=width,h=height;
        if(composite.extent.width!=w || composite.extent.height!=h) {
            composite.create(host,rgba,w,h,Usage::eColorAttachment|Usage::eTransferSrc);
            menuDepth.create(host,depth,w,h,Usage::eDepthStencilAttachment);
        }
        if(labels) paint(menuText,w,h,labels);
        colour.change(cmd,read);
        menuDepth.change(cmd,depthTarget);
        beginPass({w,h},*menuDepth.view,&composite);
        u.lens={float(width),float(height),0};
        drawBatch(Pass::resolve,18,nullptr,3,0,&menuText);
        present(width,height,0,0,&composite);
    }
    void resume() {
        if(!recording) start();
        if(!rendering) beginPass(size,*z.view,&colour,false);
    }
    RenderStats stats(bool memory) const {
        auto result=totals();
        result.gpuMs=lastGpu;
        result.passes=passTimes;
        result.worldMs=worldMs;
        result.volumeMs=volumeMs;
        result.invocations=invocations;
        if(memory) result.heapMiB=deviceMiB();
        return result;
    }
    void meter(const Meter& m) {
        if(meterVersion!=m.revision) {
            endPass();
            paint(meterImage,m.width,m.height,m.pixels.data());
            meterVersion=m.revision;
        }
        resume();
        drawBatch(Pass::overlay,17,nullptr,3,0,&meterImage);
    }
    void blackout() { resume(); drawBatch(Pass::resolve,15); }
    void inventory(const PanelState& state) {
        if(!recording) start();
        if(!inventoryImage.handle || state!=panelState) {
            panel.paint(state);
            paint(inventoryImage,state.width,state.height,panel.pixels.data());
            panelState=state;
        }
        resume();
        drawBatch(Pass::overlay,11,nullptr,3,0,&inventoryImage);
    }
    void prompt(const InteractionPrompt& p,Vec point,float slide,float progress) {
        if(!recording) start();
        if(lastPrompt!=p) {
            panel.prompt(p);
            paint(promptImage,320,192,panel.pixels.data());
            lastPrompt=p;
        }
        resume();
        u.anchor=point;
        u.scroll={slide,progress,p.rows[2]==Action::equipment ? 1.f:0.f};
        drawBatch(Pass::overlay,p.self ? 13:12,nullptr,6,0,&promptImage);
    }
    void portrait(std::span<const infantry::BodyVertex> mesh,const SelfView& view,
                  const std::array<float,24>& marks,bool changed) {
        resume();
        if(changed) geometry(portraitMesh,mesh);
        auto f=view.camera();
        u.anchor={f.x.x,f.z.x,0};
        u.scroll={view.centre,view.scale,0};
        std::memcpy(u.injuries,marks.data(),sizeof(marks));
        clearDepth(1);
        drawBatch(Pass::portrait,14,&portraitMesh,uint32_t(mesh.size()));
    }
};
} // namespace top::range::gpu
namespace top::range { using Renderer=gpu::Renderer; }
