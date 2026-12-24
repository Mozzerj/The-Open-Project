#pragma once
#include "vulkan_frame.hpp"

namespace top::range::gpu {
class Renderer : public FrameCommands, private SurfaceData {
    Params u;
    Buffer trees;
    std::array<Buffer,treeGroups> locations;
    Buffer fixed,actors,local,sprites,portraitMesh,zero;
    uint32_t vertices{},actorCount{};
    uint64_t revision{},skipped{};
    bool grid{};
    unsigned meterVersion{};
    Image meterImage,foliage,shadow,terrain,blank,noise,density,curl,inventoryImage,cardImage,promptImage;
    std::array<vk::UniqueImageView,2> layers;
    Regions lastMaps{};
    Vec lastSun{};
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
    void paint(Image& image,uint32_t w,uint32_t h,const void* data) {
        if(image.extent.width!=w || image.extent.height!=h) image.create(host,rgba,w,h);
        upload(image,data,std::size_t(w)*h*4);
    }
    void drawBatch(Pass pass,int mode,Buffer* mesh=nullptr,uint32_t count=3,uint32_t first=0,
                   Image* sheet=nullptr,uint32_t instances=1,Buffer* transforms=nullptr,uint32_t instanceStart=0) {
        if(!count || !instances) return;
        u.mode=mode;
        // Never sample an active colour attachment, even in an unused shader branch.
        pipes.bind(cmd,pass,u,{&shadow,sheet ? sheet : &blank,&opaque,&noise,&density,&curl,&terrain,
                                pass==Pass::resolve ? &scene : &blank,forest ? &foliage : &terrain});
        std::array buffers={mesh ? *mesh->handle : *zero.handle,transforms ? *transforms->handle : pass==Pass::sprites ? *sprites.handle : *zero.handle};
        std::array<vk::DeviceSize,2> offsets{};
        cmd.bindVertexBuffers(0,buffers,offsets);
        counters.batch(count,instances);
        cmd.draw(count,instances,first,instanceStart);
    }
    void world(Pass pass) {
        int mode=pass==Pass::shadow ? 0 : 1;
        drawBatch(pass,mode,&fixed,vertices);
        if(forest) for(int i=0;i<treeGroups;++i) {
            auto& g=groups[i];
            int cascade=pass==Pass::shadow ? u.layer : -1;
            drawBatch(pass==Pass::shadow ? Pass::branches : pass,mode,&trees,g.count,g.first,
                      nullptr,g.instances(cascade),&locations[i],g.offset(cascade));
        }
        drawBatch(pass,mode,&actors,actorCount);
    }
    void sunlight(const RenderFrame& f) {
        auto maps=regions(u.eye,u.sun);
        bool changed=actorCount!=f.actors.size() || revision!=f.actorRevision;
        if(changed) {
            actorCount=uint32_t(f.actors.size());
            revision=f.actorRevision;
            geometry(actors,f.actors);
        }
        for(int i=0;i<2;++i) u.maps[i]=maps[i];
        if(!changed && maps==lastMaps && lastSun==u.sun) return;
        lastMaps=maps;
        lastSun=u.sun;
        shadow.change(cmd,depthTarget);
        for(int i=0;i<2;++i) {
            u.layer=i;
            beginPass({resolution,resolution},*layers[i]);
            world(Pass::shadow);
            endPass();
        }
        shadow.change(cmd,read);
    }
    void lights(const EffectFrame& fx) {
        std::array<Light,4> chosen{};
        for(auto light:fx.lights)
            for(auto& slot:chosen) if(light.intensity>slot.intensity) std::swap(light,slot);
        if(fx.lights.size()>chosen.size()) ++skipped;
        u.lightCount=int(std::min(chosen.size(),fx.lights.size()));
        for(int i=0;i<u.lightCount;++i) {
            auto l=chosen[i];
            u.ignition[i]={l.point.x,l.point.y,l.point.z,l.intensity};
        }
    }
    void textures() {
        auto pixels=rgbaPixels(terrainPixels());
        terrain.create(host,rgba,128,128,Usage::eTransferSrc,9,8);
        upload(terrain,pixels.data(),pixels.size());
        if(forest) {
            auto maps=treePixels();
            foliage.create(host,rgba,treeSize,treeSize,{},treeLayers,treeLevels);
            upload(foliage,maps.data(),maps.size(),true);
        }
        uint32_t white=~0u;
        paint(blank,1,1,&white);
        auto randomField=[&](Image& image,uint32_t seed,int side,int z,int channels) {
            std::vector<Byte> field(side*side*z*channels);
            for(auto& b:field) { seed=seed*1664525u+1013904223u; b=Byte(seed>>24); }
            image.create(host,channels==2 ? Format::eR8G8Unorm : rgba,side,side,{},1,1,z);
            upload(image,field.data(),field.size());
        };
        randomField(noise,8617,128,1,2);
        randomField(curl,13591,32,32,4);
        constexpr int n=SmokeGrid::side;
        density.create(host,Format::eR32G32B32A32Sfloat,n,n,{},1,1,n);
        density.change(cmd,read);
    }
public:
    Renderer(Device* h,const Mesh& mesh,Forest plants={}):FrameCommands(*h) {
        vertices=uint32_t(mesh.size());
        grid=std::any_of(mesh.begin(),mesh.end(),[](const Vertex& v){return v.material==16 || v.material==19;});
        geometry(fixed,std::span<const Vertex>(mesh));
        if(plants) {
            auto models=prototypes(plants);
            geometry(trees,std::span<const Vertex>(models));
        }
        std::array<float,16> zeros{};
        zero.upload(host,zeros.data(),sizeof(zeros));
        shadow.create(host,depth,resolution,resolution,Usage::eDepthStencilAttachment,2);
        for(uint32_t i=0;i<2;++i)
            layers[i]=d.createImageViewUnique({{},*shadow.handle,vk::ImageViewType::e2D,depth,{},{Aspect::eDepth,0,1,i,1}});
        start();
        textures();
        submit();
    }
    ~Renderer() { if(pending) (void)vkDeviceWaitIdle(d); }
    uint64_t omittedLightFrames() const { return skipped; }
    void draw(const RenderFrame& f,int width,int height) {
        if(width<=0 || height<=0) return;
        start();
        counters={};
        targets(width,height);
        const auto& p=f.player;
        auto& gun=f.gun;
        u=Params{};
        u.gridRange=grid;
        u.woodland=forest!=nullptr;
        u.eye=p.camera();
        if(forest) {
            place(u.eye,p.gaze(),float(width)/height,f.lighting.sunlight());
            for(int i=0;i<treeGroups;++i) {
                auto& list=groups[i].placements;
                if(!list.empty()) locations[i].upload(host,list.data(),list.size()*sizeof(ParticleSprite));
            }
        }
        u.rightDir=p.earAxis();
        u.forwardDir=p.gaze();
        u.aspect=float(width)/height;
        u.sun=f.lighting.sunlight();
        u.sceneExposure=f.lighting.exposure;
        u.lampAxis=f.lamps.direction;
        u.lampLeft=f.lamps.left;
        u.lampRight=f.lamps.right;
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
        u.status={float(gun.ammo),float(gun.reserve),gun.fittings.reflex ? 1.f:0.f};
        lights(f.fx);
        sunlight(f);
        if(f.fx.soft) smoke.build(f.fx.particles);
        bool volume=f.fx.soft && !smoke.cells.empty();
        if(volume) {
            std::vector<Four> cells;
            cells.reserve(smoke.cells.size());
            for(auto c:smoke.cells) cells.push_back({c.smoke,c.dust,c.soil,0});
            upload(density,cells.data(),cells.size()*sizeof(Four));
            u.volumeMin=smoke.origin;
            u.volumeSize=smoke.size;
            u.flow=f.fx.flow;
        }
        auto& fx=volume ? smoke.sprites : f.fx.particles;
        sprites.upload(host,fx.data(),fx.size()*sizeof(ParticleSprite));
        beginPass(size,*z.view,&scene);
        auto view=[&](float zoom,float radius){
            u.lens={width*.5f,height*.5f,radius};
            u.halfFovTan=.62f/zoom;
            drawBatch(Pass::sky,2);
            world(Pass::solid);
            if(f.fx.soft) copyDepth();
            if(volume) drawBatch(Pass::smoke,10);
            drawBatch(Pass::sprites,6,nullptr,6,0,nullptr,uint32_t(fx.size()));
        };
        float diameter=float(std::min(width,height));
        if(!p.observing || f.pip) view(1+p.sightAlignment()*.55f,0);
        if(p.observing) {
            if(f.pip) clearDepth();
            view(Player::zoom,f.pip ? diameter*.40f : 0);
        }
        bool armed=p.armed && !p.occupied() && !p.crossing.active() && !p.pulling();
        if(!f.local.empty()) {
            geometry(local,f.local);
            drawBatch(Pass::solid,4,&local,f.lowerCount);
            if(armed) clearDepth();
            drawBatch(Pass::solid,4,&local,uint32_t(f.local.size())-f.lowerCount,f.lowerCount);
        }
        if(armed && !p.turned() && gun.flash) drawBatch(Pass::flash,7,nullptr,6);
        endPass();
        scene.change(cmd,read);
        beginPass(size,*z.view,&colour);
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
    void resume() {
        if(!recording) start();
        if(!rendering) beginPass(size,*z.view,&colour,false);
    }
    RenderStats stats(bool memory) const {
        auto result=totals();
        result.gpuMs=lastGpu;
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
        clearDepth();
        drawBatch(Pass::portrait,14,&portraitMesh,uint32_t(mesh.size()));
    }
};
} // namespace top::range::gpu
namespace top::range { using Renderer=gpu::Renderer; }
