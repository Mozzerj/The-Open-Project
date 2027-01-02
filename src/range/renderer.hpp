// presentation.hpp uses this file to submit reference OpenGL draws and manage their resources.
// It uses surface_data.hpp to provide material layers and visibility calculations to both backends.
#pragma once
#include "surface_data.hpp"
#include "shaders.hpp"
#include "smoke_shader.hpp"
#include "volume_shader.hpp"

// Small OpenGL 3.3 dispatch table. The host supplies current-context symbols.
namespace top::range {
using UInt = unsigned;
#ifdef _WIN32
#define RANGE_CALL __stdcall
#else
#define RANGE_CALL
#endif
#define RANGE_FUNCTIONS(F) \
 F(void,GenSamplers,int,UInt*) F(void,DeleteSamplers,int,const UInt*) F(void,BindSampler,UInt,UInt) F(void,SamplerParameteri,UInt,UInt,int) \
 F(const Byte*,GetStringi,UInt,UInt) F(void,GetIntegerv,UInt,int*) \
 F(void,CompressedTexImage3D,UInt,int,UInt,int,int,int,int,int,const void*) \
 F(const Byte*,GetString,UInt) F(UInt,GetError) \
 F(void,Viewport,int,int,int,int) F(void,Enable,UInt) F(void,Disable,UInt) \
 F(void,BlendFunc,UInt,UInt) F(void,DepthMask,Byte) \
 F(void,Scissor,int,int,int,int) F(void,Clear,UInt) F(void,DrawElements,UInt,int,UInt,const void*) F(void,DrawArrays,UInt,int,int) \
 F(void,VertexAttrib3f,UInt,float,float,float) F(void,DrawArraysInstanced,UInt,int,int,int) F(void,VertexAttribDivisor,UInt,UInt) \
 F(UInt,CreateShader,UInt) F(void,ShaderSource,UInt,int,const char* const*,const int*) \
 F(void,CompileShader,UInt) F(void,GetShaderiv,UInt,UInt,int*) \
 F(void,GetShaderInfoLog,UInt,int,int*,char*) F(void,DeleteShader,UInt) \
 F(UInt,CreateProgram) F(void,AttachShader,UInt,UInt) F(void,LinkProgram,UInt) \
 F(void,GetProgramiv,UInt,UInt,int*) F(void,GetProgramInfoLog,UInt,int,int*,char*) \
 F(void,UseProgram,UInt) F(int,GetUniformLocation,UInt,const char*) \
 F(void,Uniform4fv,int,int,const float*) F(void,CopyTexSubImage2D,UInt,int,int,int,int,int,int,int) \
 F(void,Uniform3fv,int,int,const float*) F(void,ActiveTexture,UInt) \
 F(void,Uniform1i,int,int) F(void,Uniform1f,int,float) F(void,Uniform3f,int,float,float,float) \
 F(void,GenVertexArrays,int,UInt*) F(void,BindVertexArray,UInt) \
 F(void,GenBuffers,int,UInt*) F(void,BindBuffer,UInt,UInt) \
 F(void,BufferData,UInt,std::ptrdiff_t,const void*,UInt) \
 F(void,VertexAttribPointer,UInt,int,UInt,Byte,int,const void*) F(void,EnableVertexAttribArray,UInt) \
 F(void,GenerateMipmap,UInt) F(void,GenTextures,int,UInt*) F(void,BindTexture,UInt,UInt) F(void,TexParameteri,UInt,UInt,int) \
 F(void,TexImage3D,UInt,int,int,int,int,int,int,UInt,UInt,const void*) \
 F(void,TexSubImage2D,UInt,int,int,int,int,int,UInt,UInt,const void*) \
 F(void,TexSubImage3D,UInt,int,int,int,int,int,int,int,UInt,UInt,const void*) \
 F(void,TexImage2D,UInt,int,int,int,int,int,UInt,UInt,const void*) \
 F(void,FramebufferTextureLayer,UInt,UInt,UInt,int,int) \
 F(void,GenFramebuffers,int,UInt*) F(void,BindFramebuffer,UInt,UInt) \
 F(void,FramebufferTexture2D,UInt,UInt,UInt,UInt,int) F(UInt,CheckFramebufferStatus,UInt) \
 F(void,DrawBuffer,UInt) F(void,ReadBuffer,UInt) \
 F(void,ReadPixels,int,int,int,int,UInt,UInt,void*) \
 F(void,DeleteTextures,int,const UInt*) F(void,DeleteBuffers,int,const UInt*) \
 F(void,DeleteFramebuffers,int,const UInt*) F(void,DeleteVertexArrays,int,const UInt*) \
 F(void,DeleteProgram,UInt)

class Renderer : private SurfaceData {
#define DECLARE(ret,name,...) ret (RANGE_CALL *name)(__VA_ARGS__) = nullptr;
    RANGE_FUNCTIONS(DECLARE)
#undef DECLARE
    UInt meterTexture{},meterVersion{};
    void batch(UInt kind,int start,int count) {
        counters.batch(count);
        DrawArrays(kind,start,count);
    }
    void repeated(UInt kind,int start,int count,int instances) {
        counters.batch(count,instances);
        DrawArraysInstanced(kind,start,count,instances);
    }
    UInt portraitVao{},portraitBuffer{};
    UInt treeVao{},treeMesh{},treeLocations[instanceGroups]{};
    void drawTrees(int cascade) {
        if(!forest) return;
        BindVertexArray(treeVao);
        for(int i=0;i<instanceGroups;++i) {
            auto& g=groups[i];
            if(!g.instances(cascade)) continue;
            if(cascade<0 && i>=treeGroups) counters.clumpTriangles+=uint64_t(g.count/3)*g.instances(cascade);
            BindBuffer(0x8892,treeLocations[i]);
            for(UInt j=0;j<3;++j)
                VertexAttribPointer(4+j,3,0x1406,0,sizeof(Plant),reinterpret_cast<void*>(g.offset(cascade)*sizeof(Plant)+j*sizeof(Vec)));
            repeated(triangles,g.first,g.count,g.instances(cascade));
        }
        BindVertexArray(vao);
    }
    UInt spriteVao{},spriteBuffer{},burstVao{},burstBuffer{},chipVao{},chipBuffer{};
    SmokeGrid smoke;
    UInt airVao{},airBuffer{},curlMap{};
    int flow{};
    UInt depthCopy{},turbulence{};
    int depthWidth{},depthHeight{},lightCount{};
    InventorySheet panel;
    PanelState cachedPanel;
    bool panelValid{};
    std::optional<InteractionPrompt> cachedPrompt;
    UInt promptTexture{},sheet{},actorVao{},actorBuffer{},bodyVao{},bodyBuffer{};
    std::uint64_t uploadedRevision{},skippedLights{};
    // The simulation mesh stays unchanged. Expand flat normals once per
    // upload, including after a section has been posed or soil has moved.
    template<class V>
    void uploadSurface(std::span<const V> mesh,UInt usage,bool fixed=false) {
        prepare(mesh);
        if(fixed) staticShelter();
        BufferData(0x8892,staging.size()*sizeof(LitVertex),staging.data(),usage);
    }
    void layout(bool lit=true) {
        using infantry::BodyVertex;
        int stride=lit ? sizeof(LitVertex) : sizeof(BodyVertex);
        for (UInt i=0;i<3;++i) {
            VertexAttribPointer(i,i==2?1:3,0x1406,0,stride,
                                reinterpret_cast<void*>(i*3*sizeof(float)));
            EnableVertexAttribArray(i);
        }
        VertexAttribPointer(3,3,0x1406,0,stride,reinterpret_cast<void*>(offsetof(BodyVertex,pattern)));
        EnableVertexAttribArray(3);
        if(lit) {
            VertexAttribPointer(9,3,0x1406,0,stride,reinterpret_cast<void*>(offsetof(LitVertex,normal)));
            EnableVertexAttribArray(9);
        }
    }
    int hitCount{},hitList{},cachedShots=-1;
    Score cachedScore{};
    int deviation{},pose{},status{},lowReady{},ignition{};
    int injuries{},anchor{},scroll{},scale{},instrument{},lens{},muzzleFlash{},muzzleDepth{};
    UInt quadIndex{};
    struct TerrainDraw { island::ViewUse use{}; PageBounds bounds; bool indexed{}; UInt array{},data{}; int count{},wide{}; std::weak_ptr<const island::Patch> source; };
    std::map<island::PatchKey,TerrainDraw> scenery;
    void drawPage(const TerrainDraw& tile,bool wide=false) {
        int count=wide ? tile.wide : tile.count;
        if(tile.indexed) {
            DrawElements(triangles,count,0x1403,nullptr);
            counters.batch(count);
        } else batch(triangles,0,count);
    }
    bool stream(const island::Pages* pages,const Soil* soil=nullptr) {
        bool changed=std::erase_if(scenery,[&](auto& item){
            if(pages && pages->contains(item.first) && item.second.source.lock()==pages->at(item.first)) return false;
            DeleteVertexArrays(1,&item.second.array);
            DeleteBuffers(1,&item.second.data);
            return true;
        });
        if(!pages) return changed;
        for(auto& [key,page]:*pages) {
            auto [it,added]=scenery.try_emplace(key);
            if(added) {
                auto& target=it->second;
                target.source=page;
                target.bounds.measure(page->mesh);
                target.indexed=preparePage(key,*page,soil);
                GenVertexArrays(1,&target.array);
                BindVertexArray(target.array);
                GenBuffers(1,&target.data);
                BindBuffer(0x8892,target.data);
                BufferData(0x8892,staging.size()*sizeof(LitVertex),staging.data(),0x88E4);
                if(target.indexed) {
                    if(!quadIndex) {
                        GenBuffers(1,&quadIndex);
                        BindBuffer(0x8893,quadIndex);
                        auto indices=quadOrder(false);
                        BufferData(0x8893,indices.size()*2,indices.data(),0x88E4);
                        counters.landscapeUpload+=indices.size()*2;
                    } else BindBuffer(0x8893,quadIndex);
                }
                layout();
                counters.landscapeUpload+=staging.size()*sizeof(LitVertex);
            }
            changed|=added || it->second.use!=pages->use(key);
            it->second.use=pages->use(key);
            it->second.count=int(island::drawSize(*pages,key,*page));
            it->second.wide=pages->split.empty() ? it->second.count : int(island::drawSize(*pages,key,*page,true));
            ++counters.landscapeTiles;
            counters.landscapeBytes+=(it->second.indexed?page->mesh.size()/6*4:page->mesh.size())*sizeof(LitVertex);
        }
        if(quadIndex) counters.landscapeBytes+=quadLimit*12;
        BindVertexArray(vao);
        return changed;
    }
    std::array<UInt,256> materialSamplers{};
    void prepareSamplers() {
        constexpr int wrap[]={0x2901,0x812F,0x8370}; // repeat, clamp to edge, mirror
        constexpr int minify[]={0x2703,0x2600,0x2601,0x2700,0x2701,0x2702};
        for(unsigned key=0;key<modelSamplers.size();++key) if(modelSamplers[key]) {
            auto s=model::Sampler::fromKey(key);
            auto& handle=materialSamplers[key];
            GenSamplers(1,&handle);
            SamplerParameteri(handle,0x2802,wrap[unsigned(s.s)]);
            SamplerParameteri(handle,0x2803,wrap[unsigned(s.t)]);
            SamplerParameteri(handle,0x2800,s.mag ? 0x2600 : 0x2601);
            SamplerParameteri(handle,0x2801,minify[unsigned(s.min)]);
        }
    }
    std::vector<UInt> propTextures,jointImages,liveImages,liveHeights;
    UInt propVao{},propBuffer{},propIndex{};
    void drawProps(Vec origin,float slope,bool depth) {
        if(props.empty()) return;
        BindVertexArray(propVao);
        auto fixedCount=unsigned(palettes.size());
        for(unsigned i=0;i<fixedCount+subjects.size();++i) {
            bool live=i>=fixedCount;
            unsigned id=i-fixedCount;
            auto prop=props[live?fixedCount:i];
            auto& instance=live ? assets().wearer : assets().models[i];
            unsigned layers=model::dressed;
            if(live) {
                prop.at=subjects[id].joints.pelvis.o;
                layers=subjects[id].layers & ~(depth ? 0u : subjects[id].hidden);
            }
            auto image=live ? liveImages[id/pageSize] : jointImages[i];
            if(image) {
                ActiveTexture(0x84C2);
                BindTexture(texture,image);
            }
            auto span=prop.select(origin,slope,depth);
            auto& p=propPoses[live?fixedCount+id%pageSize:i];
            VertexAttrib3f(4,p.point.x,p.point.y,p.point.z);
            VertexAttrib3f(5,p.variation.x,p.variation.y,p.variation.z);
            VertexAttrib3f(6,p.velocity.x,p.velocity.y,0);
            drawLayers(span,instance,layers,[&](auto sub){
                if(!depth && sub.image!=model::none) {
                    ActiveTexture(0x84C1);
                    BindTexture(texture,propTextures[sub.image]);
                    BindSampler(1,materialSamplers[sub.sampler]);
                }
                DrawElements(triangles,sub.count,0x1405,reinterpret_cast<void*>(uintptr_t(sub.first)*4));
                counters.batch(sub.count);
            },live ? &subjects[id].look : nullptr);
        }
        ActiveTexture(0x84C2);BindTexture(texture,depthCopy);ActiveTexture(0x84C0);
        if(!depth && !propTextures.empty()) {
            BindSampler(1,0);
            ActiveTexture(0x84C1);BindTexture(texture,sheet);ActiveTexture(0x84C0);
        }
        BindVertexArray(vao);
    }
    UInt program{}, vao{}, buffer{}, shadow{}, fbo{};
    int vertices{}, mode{}, eye{}, aspect{}, direction{}, lateral{};
    static constexpr UInt texture=0x0DE1, framebuffer=0x8D40, depth_test=0x0B71;
    static constexpr UInt triangles=4, depth_bit=0x100, colour_bit=0x4000;

    void check(const char* phase) {
        if (auto code=GetError()) throw std::runtime_error(std::string(phase)+" GL error "+std::to_string(code));
    }
    void compile(UInt kind,const char* code) {
        auto shader=CreateShader(kind);
        const char* sources[]{code,smoke_source,volume_source};
        ShaderSource(shader,kind==0x8B30 ? 3 : 1,sources,nullptr);
        CompileShader(shader);
        int ok=0;
        GetShaderiv(shader,0x8B81,&ok);
        if (!ok) {
            char log[4096]{};
            GetShaderInfoLog(shader,sizeof(log),nullptr,log);
            DeleteShader(shader);
            throw std::runtime_error(std::string("Shader compile: ")+log);
        }
        AttachShader(program,shader);
        DeleteShader(shader);
    }
    // Reuse one small, tileable pair of noise fields across all billows.
    void createTurbulence() {
        std::array<Byte,128*128*2> field;
        std::uint32_t random=8617;
        for(auto& value:field) {
            random=random*1664525u+1013904223u;
            value=Byte(random>>24);
        }
        GenTextures(1,&turbulence);
        ActiveTexture(0x84C3);
        BindTexture(texture,turbulence);
        for(UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2601);
        TexImage2D(texture,0,0x822B,128,128,0,0x8227,0x1401,field.data()); // RG8
        ActiveTexture(0x84C0);
    }
    void uploadSmoke(Vec drift) {
        constexpr UInt tex3D=0x806F;
        auto bind=[&](UInt& id) {
            GenTextures(1,&id);
            BindTexture(tex3D,id);
            for(UInt key:{0x2800,0x2801}) TexParameteri(tex3D,key,0x2601);
        };
        if(!curlMap) {
            ActiveTexture(0x84C5);
            bind(curlMap);
            std::vector<Byte> field(32*32*32*4);
            std::uint32_t random=13591;
            for(auto& v:field) {
                random=random*1664525u+1013904223u;
                v=Byte(random>>24);
            }
            TexImage3D(tex3D,0,0x8058,32,32,32,0,0x1908,0x1401,field.data());
        }
        ActiveTexture(0x84C0);
        Uniform3f(flow,drift.x,drift.y,drift.z);
    }
    // Keep texels in framebuffer coordinates for gl_FragCoord lookups.
    void captureDepth(int width,int height,int x,int y) {
        ActiveTexture(0x84C2);
        if(!depthCopy) {
            GenTextures(1,&depthCopy);
            BindTexture(texture,depthCopy);
            for(UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2600);
        }
        if(width!=depthWidth || height!=depthHeight) {
            TexImage2D(texture,0,0x81A6,width,height,0,0x1902,0x1405,nullptr);
            depthWidth=width;
            depthHeight=height;
        }
        CopyTexSubImage2D(texture,0,x,y,x,y,width-2*x,height-2*y);
        ActiveTexture(0x84C0);
    }
    UInt treeMaps{},terrainMaps{},stoneMaps{},lakeMap{};
    void loadTrees() {
        auto pixels=treePixels();
        constexpr UInt target=0x8C1A;
        ActiveTexture(0x84C8);
        GenTextures(1,&treeMaps);
        BindTexture(target,treeMaps);
        int offset=0,level=0;
        for(int size=treeSize;size;size/=2) {
            TexImage3D(target,level++,0x8058,size,size,treeLayers,0,0x1908,0x1401,pixels.data()+offset);
            offset+=size*size*4*treeLayers;
        }
        TexParameteri(target,0x2801,0x2703);
        TexParameteri(target,0x2800,0x2601);
        ActiveTexture(0x84C0);
    }
    void loadTerrain() {
        constexpr UInt arrayTarget=0x8C1A;
        auto bytes=terrainPixels();
        Uniform1i(GetUniformLocation(program,"lakeMap"),10);
        if(auto field=reflectionPixels();!field.empty()) {
            Uniform4fv(GetUniformLocation(program,"lakeCoords"),1,lakeCoords.data());
            Uniform4fv(GetUniformLocation(program,"lakeHeights"),1,lakeHeights.data());
            ActiveTexture(0x84CA);
            GenTextures(1,&lakeMap);
            BindTexture(texture,lakeMap);
            TexImage2D(texture,0,0x8058,reliefSide,reliefSide,0,0x1908,0x1401,field.data());
            for(UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2601);
            for(UInt key:{0x2802,0x2803}) TexParameteri(texture,key,0x812F);
        }
        Uniform1i(GetUniformLocation(program,"terrainMaps"),6);
        ActiveTexture(0x84C6);
        GenTextures(1,&terrainMaps);
        BindTexture(arrayTarget,terrainMaps);
        auto side=terrainSize(bytes.size());
        TexImage3D(arrayTarget,0,0x8051,side,side,terrainLayers(),0,0x1907,0x1401,bytes.data());
        TexParameteri(arrayTarget,0x2801,0x2703);
        TexParameteri(arrayTarget,0x2800,0x2601);
        GenerateMipmap(arrayTarget);
        Uniform1i(GetUniformLocation(program,"stoneMaps"),9);
        if(auto bed=photoBed();bed && bed->scanSize) {
            int count=0;
            GetIntegerv(0x821D,&count);
            for(int i=0;i<count;++i) {
                if(std::string_view(reinterpret_cast<const char*>(GetStringi(0x1F03,i)))!="GL_EXT_texture_compression_s3tc") continue;
                ActiveTexture(0x84C9);
                GenTextures(1,&stoneMaps);
                BindTexture(arrayTarget,stoneMaps);
                int offset=0,level=0;
                for(int n=int(bed->scanSize);n;n/=2) {
                    int bytes=2*std::max(16,n*n);
                    CompressedTexImage3D(arrayTarget,level++,0x83F3,n,n,2,0,bytes,bed->scan.data()+offset);
                    offset+=bytes;
                }
                TexParameteri(arrayTarget,0x2801,0x2703);
                break;
            }
        }
        ActiveTexture(0x84C0);
    }
    UInt target{},radiance{},sceneDepth{};
    int targetWidth{},targetHeight{};
    UInt medium{};
    int volumeData{};
    struct WeatherTarget { UInt buffer{},image{}; int width{},height{}; };
    WeatherTarget weatherLight,weatherHalf,previousSky;
    void createMedium() {
        // The profile bakes X, Z and altitude once. Motion changes only
        // the coordinates. Keep a complete sampler for disabled profiles.
        auto& field=assets().volume.field;
        unsigned empty=0;
        auto bytes=field && !field->empty() ? field->data() : nullptr;
        int side=bytes ? VolumeProfile::side : 1;
        int levels=bytes ? VolumeProfile::levels : 1;
        GenTextures(1,&medium);
        ActiveTexture(0x84C4);
        BindTexture(0x806F,medium);
        for(UInt key:{0x2800,0x2801}) TexParameteri(0x806F,key,0x2601);
        TexImage3D(0x806F,0,0x8058,side,side,levels,0,0x1908,0x1401,
                   bytes ? static_cast<const void*>(bytes) : &empty);
        ActiveTexture(0x84C0);
    }
    // Both weather targets are colour-only. Leave the original scene
    // depth attached and untouched for local smoke and subsequent draws.
    void weatherTarget(WeatherTarget& out,int w,int h) {
        if(!out.buffer) {
            GenFramebuffers(1,&out.buffer);
            GenTextures(1,&out.image);
        }
        BindFramebuffer(framebuffer,out.buffer);
        if(out.width!=w || out.height!=h) {
            ActiveTexture(0x84C7);
            BindTexture(texture,out.image);
            TexImage2D(texture,0,0x881A,w,h,0,0x1908,0x1406,nullptr);
            for(UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2601);
            for(UInt key:{0x2802,0x2803}) TexParameteri(texture,key,0x812F);
            FramebufferTexture2D(framebuffer,0x8CE0,texture,out.image,0);
            BindTexture(texture,0);
            if(CheckFramebufferStatus(framebuffer)!=0x8CD5)
                throw std::runtime_error("Weather framebuffer incomplete");
            out.width=w;
            out.height=h;
        }
        Viewport(0,0,w,h);
    }
    void drawWeather(int w,int h,int x,int y) {
        Disable(depth_test);
        Disable(0x0C11);
        weatherTarget(weatherLight,(w+23)/24,12*((h+23)/24));
        Uniform1i(mode,19);
        batch(triangles,0,3);
        weatherTarget(weatherHalf,(w+1)/2,(h+1)/2);
        ActiveTexture(0x84C1);
        BindTexture(texture,weatherLight.image);
        ActiveTexture(0x84C7);
        BindTexture(texture,previousSky.image);
        // Include every half texel touching the lens, including odd edges.
        if(x || y) {
            Enable(0x0C11);
            Scissor(x/2,y/2,(w-x+1)/2-x/2,(h-y+1)/2-y/2);
        }
        Uniform1i(mode,20);
        batch(triangles,0,3);
        BindFramebuffer(framebuffer,target);
        Viewport(0,0,w,h);
        if(x || y) Scissor(x,y,w-2*x,h-2*y);
        ActiveTexture(0x84C7);
        BindTexture(texture,weatherHalf.image);
        Enable(0x0BE2);
        BlendFunc(1,0x0303);
        Uniform1i(mode,21);
        batch(triangles,0,3);
        Disable(0x0BE2);
        BindTexture(texture,0);
        ActiveTexture(0x84C1);
        BindTexture(texture,sheet);
        ActiveTexture(0x84C0);
        Enable(depth_test);
    }
    void beginScene(int w,int h) {
        if(!target) {
            GenFramebuffers(1,&target);
            GenTextures(1,&radiance);
            GenTextures(1,&sceneDepth);
        }
        BindFramebuffer(framebuffer,target);
        ActiveTexture(0x84C7);
        if(w!=targetWidth || h!=targetHeight) {
            for(auto id:{radiance,sceneDepth}) {
                bool rgb=id==radiance;
                BindTexture(texture,id);
                TexImage2D(texture,0,rgb ? 0x881A : 0x81A6,w,h,0,rgb ? 0x1908 : 0x1902,0x1406,nullptr);
                for(UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2600);
                FramebufferTexture2D(framebuffer,rgb ? 0x8CE0 : 0x8D00,texture,id,0);
            }
            if(CheckFramebufferStatus(framebuffer)!=0x8CD5)
                throw std::runtime_error("HDR framebuffer incomplete");
            targetWidth=w;
            targetHeight=h;
        }
        BindTexture(texture,0);
        ActiveTexture(0x84C0);
    }
    void resolveScene() {
        BindFramebuffer(framebuffer,0);
        ActiveTexture(0x84C7);
        BindTexture(texture,radiance);
        ActiveTexture(0x84C0);
        Disable(depth_test);
        Uniform1i(mode,16);
        batch(triangles,0,3);
    }
    static constexpr UInt layers=0x8C1A;
    Regions cachedMaps{};
    Vec cachedSun{},cachedFlare{},shadowEye{};
    bool movingShadow{};
    void bake() {
        GenTextures(1,&shadow);
        BindTexture(layers,shadow);
        TexImage3D(layers,0,0x81A6,resolution,resolution,2,0,0x1902,0x1405,nullptr);
        for(UInt key:{0x2800,0x2801}) TexParameteri(layers,key,0x2601);
        for(UInt key:{0x2802,0x2803}) TexParameteri(layers,key,0x812F);
        TexParameteri(layers,0x884C,0x884E);
        BindTexture(layers,0);
        GenFramebuffers(1,&fbo);
        BindFramebuffer(framebuffer,fbo);
        FramebufferTextureLayer(framebuffer,0x8D00,shadow,0,0);
        DrawBuffer(0);
        ReadBuffer(0);
        if(CheckFramebufferStatus(framebuffer)!=0x8CD5)
            throw std::runtime_error("Shadow framebuffer incomplete");
        BindFramebuffer(framebuffer,0);
        check("Shadow pass");
    }

    template<class Resolver>
    explicit Renderer(Resolver resolve) {
#define LOAD(ret,name,...) name=reinterpret_cast<decltype(name)>(resolve("gl" #name)); \
        if (!name) throw std::runtime_error("OpenGL 3.3 required, missing gl" #name);
        RANGE_FUNCTIONS(LOAD)
#undef LOAD
    }
public:
    // Finish dispatch first so destruction runs even on partial GPU setup.
    template<class Resolver>
    Renderer(Resolver resolve,const Mesh& mesh,Forest plants={}) : Renderer(resolve) {
        std::cout << "OpenGL " << GetString(0x1F02) << " device=" << GetString(0x1F01)
                  << " triangles=" << mesh.size()/3 << std::endl;
        program=CreateProgram();
        compile(0x8B31,vertex_source);
        compile(0x8B30,fragment_source);
        LinkProgram(program);
        int ok=0;
        GetProgramiv(program,0x8B82,&ok);
        if (!ok) {
            char log[4096]{};
            GetProgramInfoLog(program,sizeof(log),nullptr,log);
            throw std::runtime_error(std::string("Shader link: ")+log);
        }
        UseProgram(program);
        Uniform1i(GetUniformLocation(program,"shedLamps"),hasShedLamps(mesh));
        Uniform1i(GetUniformLocation(program,"woodland"),plants!=nullptr);
        lowReady=GetUniformLocation(program,"lowReady");
        muzzleDepth=GetUniformLocation(program,"muzzleDepth");
        muzzleFlash=GetUniformLocation(program,"muzzleFlash");
        deviation=GetUniformLocation(program,"deviation");
        pose=GetUniformLocation(program,"pose");
        ignition=GetUniformLocation(program,"ignition[0]");
        lightCount=GetUniformLocation(program,"lightCount");
        Uniform1i(GetUniformLocation(program,"opaqueDepth"),2);
        Uniform1i(GetUniformLocation(program,"turbulence"),3);
        Uniform1i(GetUniformLocation(program,"medium"),4);
        Uniform1i(GetUniformLocation(program,"curlField"),5);
        volumeData=GetUniformLocation(program,"volumeData[0]");
        flow=GetUniformLocation(program,"flow");
        createTurbulence();
        createMedium();
        status=GetUniformLocation(program,"status");
        lens=GetUniformLocation(program,"lens");
        injuries=GetUniformLocation(program,"injuries[0]");
        anchor=GetUniformLocation(program,"anchor");
        scroll=GetUniformLocation(program,"scroll");
        scale=GetUniformLocation(program,"halfFovTan");
        instrument=GetUniformLocation(program,"instrument");
        mode=GetUniformLocation(program,"mode");
        eye=GetUniformLocation(program,"eye");
        direction=GetUniformLocation(program,"forwardDir");
        lateral=GetUniformLocation(program,"rightDir");
        aspect=GetUniformLocation(program,"aspect");
        Uniform1i(GetUniformLocation(program,"shadowMap"),0);
        Uniform1i(GetUniformLocation(program,"radiance"),7);
        loadTerrain();
        Uniform1i(GetUniformLocation(program,"treeMaps"),8);
        if(plants) loadTrees();
        hitCount=GetUniformLocation(program,"hitCount");
        hitList=GetUniformLocation(program,"hits[0]");
        Uniform1i(GetUniformLocation(program,"sheet"),1);
        GenTextures(1,&sheet);
        ActiveTexture(0x84C1);
        GenTextures(1,&meterTexture);
        GenTextures(1,&promptTexture);
        for(auto id:{meterTexture,promptTexture,sheet}) {
            BindTexture(texture,id);
            for (UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2601);
            for (UInt key:{0x2802,0x2803}) TexParameteri(texture,key,0x812F);
        }
        ActiveTexture(0x84C0);
        GenVertexArrays(1,&vao);
        BindVertexArray(vao);
        GenBuffers(1,&buffer);
        BindBuffer(0x8892,buffer);
        vertices=int(mesh.size());
        uploadSurface(std::span<const Vertex>(mesh),0x88E4,true);
        layout();
        registerVehicles();
        if(!assets().models.empty() || assets().wearer.asset || !propImages.empty()) {
            std::vector<LitVertex> v;
            std::vector<unsigned> ix;
            prepareSkins();
            jointImages.resize(palettes.size());
            for(unsigned i=0;i<palettes.size();i++) if(!palettes[i].rows.empty()) {
                GenTextures(1,&jointImages[i]);
                BindTexture(texture,jointImages[i]);
                TexImage2D(texture,0,0x8814,3,int(palettes[i].rows.size()),0,0x1908,0x1406,nullptr);
                for(auto param:{0x2800,0x2801}) TexParameteri(texture,param,0x2600);
            }
            packProps(v,ix);
            prepareSamplers();
            for(auto* data:propImages) {
                ModelPixels pixels(*data);
                GenTextures(1,&propTextures.emplace_back());
                BindTexture(texture,propTextures.back());
                TexImage2D(texture,0,0x8C43,pixels.width,pixels.height,0,0x1908,0x1401,pixels.rgba.data());
                GenerateMipmap(texture);
            }
            propImages.clear();
            GenVertexArrays(1,&propVao);
            BindVertexArray(propVao);
            GenBuffers(1,&propBuffer);
            BindBuffer(0x8892,propBuffer);
            BufferData(0x8892,v.size()*sizeof(LitVertex),v.data(),0x88E4);
            layout();
            GenBuffers(1,&propIndex);
            BindBuffer(0x8893,propIndex);
            BufferData(0x8893,ix.size()*sizeof(unsigned),ix.data(),0x88E4);
            BindVertexArray(vao);
            BindBuffer(0x8892,buffer);
        }
        if(plants) {
            auto models=prototypes(plants);
            GenVertexArrays(1,&treeVao);
            BindVertexArray(treeVao);
            GenBuffers(1,&treeMesh);
            BindBuffer(0x8892,treeMesh);
            uploadSurface(std::span<const Vertex>(models),0x88E4);
            layout();
            GenBuffers(instanceGroups,treeLocations);
            for(UInt i:{4u,5u,6u}) { EnableVertexAttribArray(i); VertexAttribDivisor(i,1); }
        }
        GenVertexArrays(1,&bodyVao);
        BindVertexArray(bodyVao);
        GenBuffers(1,&bodyBuffer);
        BindBuffer(0x8892,bodyBuffer);
        layout();
        GenVertexArrays(1,&actorVao);
        BindVertexArray(actorVao);
        GenBuffers(1,&actorBuffer);
        BindBuffer(0x8892,actorBuffer);
        layout();
        GenVertexArrays(1,&portraitVao);
        BindVertexArray(portraitVao);
        GenBuffers(1,&portraitBuffer);
        BindBuffer(0x8892,portraitBuffer);
        layout(false);
        auto instances=[&](UInt& array,UInt& buffer) {
            GenVertexArrays(1,&array);
            BindVertexArray(array);
            GenBuffers(1,&buffer);
            BindBuffer(0x8892,buffer);
            static_assert(sizeof(ParticleSprite)==5*sizeof(Vec));
            for(UInt i=0;i<5;++i) {
                VertexAttribPointer(4+i,3,0x1406,0,sizeof(ParticleSprite),
                                    reinterpret_cast<void*>(i*sizeof(Vec)));
                EnableVertexAttribArray(4+i);
                VertexAttribDivisor(4+i,1);
            }
        };
        instances(airVao,airBuffer);
        instances(spriteVao,spriteBuffer);
        instances(chipVao,chipBuffer);
        instances(burstVao,burstBuffer);
        BindVertexArray(vao);
        bake();
    }
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;
    ~Renderer() {
        UseProgram(0);
        DeleteFramebuffers(1,&target);
        DeleteTextures(1,&radiance);
        DeleteTextures(1,&sceneDepth);
        DeleteTextures(1,&medium);
        DeleteTextures(1,&lakeMap);
        for(auto* out:{&weatherLight,&weatherHalf,&previousSky}) {
            DeleteFramebuffers(1,&out->buffer);
            DeleteTextures(1,&out->image);
        }
        DeleteFramebuffers(1,&fbo);
        DeleteVertexArrays(1,&airVao);
        DeleteBuffers(1,&airBuffer);
        DeleteTextures(1,&curlMap);
        DeleteTextures(1,&turbulence);
        DeleteTextures(1,&depthCopy);
        DeleteTextures(1,&meterTexture);
        DeleteTextures(1,&promptTexture);
        DeleteTextures(1,&sheet);
        DeleteTextures(1,&treeMaps);
        DeleteTextures(1,&stoneMaps);
        DeleteTextures(1,&terrainMaps);
        DeleteTextures(1,&shadow);
        stream(nullptr);
        if(quadIndex) DeleteBuffers(1,&quadIndex);
        DeleteVertexArrays(1,&portraitVao);
        DeleteBuffers(1,&portraitBuffer);
        if(treeVao) {
            DeleteVertexArrays(1,&treeVao);
            DeleteBuffers(1,&treeMesh);
            DeleteBuffers(instanceGroups,treeLocations);
        }
        DeleteVertexArrays(1,&spriteVao);
        DeleteBuffers(1,&spriteBuffer);
        DeleteVertexArrays(1,&burstVao);
        DeleteBuffers(1,&burstBuffer);
        DeleteVertexArrays(1,&chipVao);
        DeleteBuffers(1,&chipBuffer);
        DeleteVertexArrays(1,&bodyVao);
        DeleteBuffers(1,&bodyBuffer);
        DeleteVertexArrays(1,&actorVao);
        DeleteBuffers(1,&actorBuffer);
        if(propVao) {
            for(auto id:liveImages) DeleteTextures(1,&id);
            for(auto id:jointImages) DeleteTextures(1,&id);
            for(auto id:propTextures) DeleteTextures(1,&id);
            for(auto id:materialSamplers) if(id) DeleteSamplers(1,&id);
            DeleteBuffers(1,&propBuffer);
            DeleteBuffers(1,&propIndex);
            DeleteVertexArrays(1,&propVao);
        }
        DeleteVertexArrays(1,&vao);
        DeleteBuffers(1,&buffer);
        DeleteProgram(program);
    }
    std::uint64_t omittedLightFrames() const { return skippedLights; }
    void draw(const RenderFrame& frame,int width,int height) {
        const auto& p=frame.player;
        counters={};
        const auto& gun=frame.gun;
        const auto& score=frame.score;
        const auto& animated=frame.actors;
        bool pip=frame.pip;
        if (width<=0 || height<=0) return;
        static_assert(sizeof(Vec)==3*sizeof(float) && Score::maxShots==80);
        UseProgram(program);
        BindVertexArray(vao);
        animate(frame.characters,[&](unsigned page,unsigned w,unsigned h,const void* data){
            ActiveTexture(0x84C2);
            if(page>=liveImages.size()) {liveImages.resize(page+1);liveHeights.resize(page+1);}
            auto& id=liveImages[page];
            if(!id) GenTextures(1,&id);
            BindTexture(texture,id);
            if(liveHeights[page]!=h) {
                liveHeights[page]=h;
                TexImage2D(texture,0,0x8814,w,h,0,0x1908,0x1406,data);
                for(auto param:{0x2800,0x2801}) TexParameteri(texture,param,0x2600);
            } else TexSubImage2D(texture,0,0,0,w,h,0x1908,0x1406,data);
            BindTexture(texture,depthCopy);
        });
        for(unsigned i=0;i<palettes.size();i++) {
            auto& palette=palettes[i];
            if(!palette.evaluate(double(frame.animationTick)*.01)) continue;
            skinChanged=true;
            ActiveTexture(0x84C2);
            BindTexture(texture,jointImages[i]);
            TexSubImage2D(texture,0,0,0,3,int(palette.rows.size()),0x1908,0x1406,palette.rows.data());
            BindTexture(texture,depthCopy);
        }
        Disable(0x8DB9); // The resolve performs sRGB encoding.
        ActiveTexture(0x84C6);
        BindTexture(0x8C1A,terrainMaps);
        if(lakeMap) {
            ActiveTexture(0x84CA);
            BindTexture(texture,lakeMap);
        }
        if(stoneMaps) {
            ActiveTexture(0x84C9);
            BindTexture(0x8C1A,stoneMaps);
        }
        ActiveTexture(0x84C8);
        BindTexture(0x8C1A,treeMaps);
        ActiveTexture(0x84C1);
        BindTexture(texture,sheet);
        ActiveTexture(0x84C0);
        Uniform1i(hitCount,score.count);
        if (score.count) Uniform3fv(hitList,score.count,&score.hits.front().x);
        bool present=!animated.empty();
        bool upload=present && uploadedRevision!=frame.actorRevision;
        if(upload) {
            BindBuffer(0x8892,actorBuffer);
            uploadSurface(animated,0x88E0);
            uploadedRevision=frame.actorRevision;
        }
        bool pageChange=stream(frame.scenery,frame.marks);
        counters.pendingTiles=frame.pending;
        auto air=frame.airProfile();
        Uniform3f(GetUniformLocation(program,"airProfile"),air.x,air.y,air.z);
        auto weather=frame.volumeUniforms();
        weather[3][3]=skyHistory.update(frame,width,height,air);
        if(weather[3][3]>1) std::swap(weatherHalf,previousSky);
        Uniform4fv(volumeData,4,weather[0].data());
        ActiveTexture(0x84C4);
        BindTexture(0x806F,medium);
        ActiveTexture(0x84C0);
        auto at=p.renderEye();
        auto oldView=lastView;
        vegetation(frame,float(width)/height,[&](int i,const Plant* data,size_t bytes) {
            BindBuffer(0x8892,treeLocations[i]);
            BufferData(0x8892,bytes,data,0x88E0);
        });
        Vec sun=frame.lighting.caster();
        Uniform1f(GetUniformLocation(program,"sceneExposure"),frame.lighting.exposure);
        auto waves=frame.lighting.waves;
        Uniform3f(GetUniformLocation(program,"waves"),waves.x,waves.y,waves.z);
        auto wet=assets().wetLook;
        Uniform3f(GetUniformLocation(program,"wetLook"),wet.x,wet.y,wet.z);
        Uniform1f(GetUniformLocation(program,"grainStrength"),assets().grainStrength);
        Uniform1f(GetUniformLocation(program,"rutFill"),frame.marks && frame.marks->weather.layout ? frame.marks->weather.layout->rutFill : 0);
        auto canopySample=reflectedCanopy(frame);
        Uniform4fv(GetUniformLocation(program,"canopySky[0]"),32,canopySample.data());
        auto bed=photoBed();
        Vec lift=frame.marks && frame.marks->area.map ? frame.marks->area.map->winter : Vec{};
        Uniform3f(GetUniformLocation(program,"snowLift"),lift.x,lift.y,lift.z);
        Vec stone=bed ? bed->stone : Vec{},ranges=bed ? bed->ranges : Vec{};
        Uniform3f(GetUniformLocation(program,"stoneProfile"),stone.x,stone.y,stone.z);
        Uniform3f(GetUniformLocation(program,"stoneRanges"),ranges.x,ranges.y,ranges.z);
        Vec scan=bed ? bed->scanRange : Vec{};
        if(!stoneMaps) scan.x=0; // No BC scan. Keep the packed atlas fade distances.
        Uniform3f(GetUniformLocation(program,"scanRange"),scan.x,scan.y,scan.z);
        if(bed && bed->scanSize) {
            Uniform3f(GetUniformLocation(program,"scanSteps"),bed->scanSteps.x,bed->scanSteps.y,bed->scanSteps.z);
            Uniform3f(GetUniformLocation(program,"scanSnow"),bed->scanSnow.x,bed->scanSnow.y,bed->scanSnow.z);
        }
        auto depth=assets().reliefDepth;
        Uniform3f(GetUniformLocation(program,"reliefDepth"),depth.x,depth.y,depth.z);
        auto bend=frame.lighting.grassMotion;
        Uniform3f(GetUniformLocation(program,"grassMotion"),bend.x,bend.y,bend.z);
        Uniform1f(GetUniformLocation(program,"foliageSnow"),frame.lighting.foliageSnow());
        auto region=frame.lighting.weatherMap;
        Uniform3f(GetUniformLocation(program,"weatherMap"),region.x,region.y,region.z);
        if(region.z>0) Uniform4fv(GetUniformLocation(program,"seasonData[0]"),24,frame.lighting.seasons[0].data());
        Uniform1i(GetUniformLocation(program,"lampCount"),frame.lamps.count);
        if(frame.lamps.count) Uniform4fv(GetUniformLocation(program,"lampData[0]"),
                                       frame.lamps.count*3,frame.lamps.vectors.front().data());
        bool shared=frame.lighting.sharedShadows();
        Vec second=shared ? frame.lighting.nightCaster : Vec{};
        Regions maps=regions(at,sun,second);
        // The reference path has no upload mirror to compare caster lists.
        // A page can vanish or switch between projections with no byte upload.
        bool refresh=skinChanged || pageChange || upload || present!=movingShadow ||
                     cachedSun!=sun || cachedFlare!=second || coverChanged || oldView!=lastView;
        if(!refresh && !scenery.empty() && shadowEye!=at)
            for(auto& [key,tile]:scenery) if(tile.use!=island::ViewUse::surround &&
                (casts(key,at,0)!=casts(key,shadowEye,0) || casts(key,at,1)!=casts(key,shadowEye,1))) {
                refresh=true;
                break;
            }
        shadowEye=at;
        if(sun.y<=0) cachedSun={};
        else if(refresh || cachedMaps!=maps) {
            auto previous=cachedMaps;
            movingShadow=present;
            cachedSun=sun;
            cachedFlare=second;
            cachedMaps=maps;
            Uniform4fv(GetUniformLocation(program,"maps[0]"),2,maps[0].data());
            BindTexture(layers,0);
            BindFramebuffer(framebuffer,fbo);
            Viewport(0,0,resolution,resolution);
            Enable(depth_test);
            Uniform1i(mode,0);
            for(int i=0;i<(frame.lighting.lunarShadows() && !shared ? 1 : 2);++i) {
                // The reference path does not retain plant or terrain caster lists.
                if(!refresh && !forest && scenery.empty() && previous[i]==maps[i]) continue;
                ++workStats.shadowLayers;
                Vec light=i && shared ? second : sun;
                Vec sx=infantry::unit(infantry::cross({0,1,0},light)),sy=infantry::cross(light,sx);
                Uniform3f(GetUniformLocation(program,"sun"),light.x,light.y,light.z);
                FramebufferTextureLayer(framebuffer,0x8D00,shadow,0,i);
                Uniform1i(GetUniformLocation(program,"layer"),i);
                Clear(depth_bit);
                ShadowTally tally{counters};
                auto& shadowCost=workStats.shadows[i];
                batch(triangles,0,vertices);
                tally.mark(shadowCost.structures);
                drawProps(at,1,true);
                tally.mark(shadowCost.models);
                for(auto& [key,tile]:scenery) if(tile.use!=island::ViewUse::surround && casts(key,at,shared ? 0 : i) && tile.bounds.inSun(sx,sy,maps[i],lift.y*lift.z)) {
                    BindVertexArray(tile.array);
                    drawPage(tile);
                }
                BindVertexArray(vao);
                tally.mark(shadowCost.pages);
                drawTrees(i);
                tally.mark(shadowCost.plants);
                if(present) {
                    BindVertexArray(actorVao);
                    batch(triangles,0,int(animated.size()));
                    BindVertexArray(vao);
                }
                tally.mark(shadowCost.moving);
            }
        }
        const auto& moon=frame.lighting.moon;
        auto vector=[&](const char* name,Vec d,float intensity){
            float value[]={d.x,d.y,d.z,intensity};
            Uniform4fv(GetUniformLocation(program,name),1,value);
        };
        vector("lunar",moon.direction,moon.light);
        vector("phaseSun",moon.toSun,moon.disc);
        auto flare=frame.lighting.nightCaster;
        Uniform3f(GetUniformLocation(program,"nightCaster"),flare.x,flare.y,flare.z);
        sun=frame.lighting.sunlight();
        auto daylight=frame.lighting.daylight(sun.y);
        Uniform4fv(GetUniformLocation(program,"daylight"),1,daylight.data());
        Uniform3f(GetUniformLocation(program,"sun"),sun.x,sun.y,sun.z);
        BindTexture(layers,shadow);
        beginScene(width,height);
        auto axis=p.earAxis();
        auto look=p.gaze();
        Viewport(0,0,width,height);
        Uniform3f(eye,at.x,at.y,at.z);
        Uniform3f(direction,look.x,look.y,look.z);
        Uniform3f(lateral,axis.x,axis.y,axis.z);
        Uniform1f(aspect,float(width)/height);
        const float diameter=float(std::min(width,height));
        auto particles=[&](int pass,int count,bool burst=false) {
            constexpr UInt blend=0x0BE2;
            Enable(blend);
            BlendFunc(0x0302,0x0303); // source alpha, one minus source alpha
            DepthMask(0);
            Uniform1i(mode,pass);
            if(pass==6) {
                BindVertexArray(burst?burstVao:spriteVao);
                repeated(triangles,0,burst?6*assets().emitters.sparkCount:6,count);
                BindVertexArray(vao);
            } else batch(triangles,0,6);
            DepthMask(1);
            Disable(blend);
        };
        if(!frame.fx.bursts.empty()) {
            BindBuffer(0x8892,burstBuffer);
            BufferData(0x8892,frame.fx.bursts.size()*sizeof(ParticleSprite),frame.fx.bursts.data(),0x88E0);
        }
        auto countImpacts=int(frame.fx.debris.size());
        if(countImpacts) {
            BindBuffer(0x8892,chipBuffer);
            BufferData(0x8892,countImpacts*sizeof(ParticleSprite),frame.fx.debris.data(),0x88E0);
        }
        if(countImpacts || !frame.fx.bursts.empty()) {
            Uniform1f(GetUniformLocation(program,"burstTime"),frame.fx.clock);
            auto spec=frame.fx.burstParameters();
            Uniform4fv(GetUniformLocation(program,"burstData[0]"),4,spec[0].data());
        }
        Uniform4fv(GetUniformLocation(program,"hotZone"),1,frame.fx.hot.data());
        Uniform1f(GetUniformLocation(program,"heatTime"),frame.fx.clock*.01f);
        if(frame.fx.soft) smoke.prepare(frame,float(width)/height);
        bool volume=frame.fx.soft && !smoke.cells.empty();
        if(volume) {
            uploadSmoke(frame.fx.flow);
            BindBuffer(0x8892,airBuffer);
            BufferData(0x8892,smoke.cells.size()*sizeof(ParticleSprite),smoke.cells.data(),0x88E0);
        }
        const auto& sprites=(frame.fx.soft) ? smoke.sprites : frame.fx.particles;
        if(!sprites.empty()) {
            BindBuffer(0x8892,spriteBuffer);
            BufferData(0x8892,sprites.size()*sizeof(ParticleSprite),sprites.data(),0x88E0);
        }
        Uniform1f(muzzleFlash,gun.flash);
        Uniform1f(muzzleDepth,gun.fittings.muzzle()+.02f);
        auto view=[&](float zoom,float radius) {
            float clip=radius>0 ? radius : p.observing && zoom==Player::zoom ? .5f*std::min(width,height) : 0.f;
            int x=0,y=0;
            if(clip>0) {
                x=std::max(0,int(width*.5f-clip)-1);
                y=std::max(0,int(height*.5f-clip)-1);
                Enable(0x0C11);
                Scissor(x,y,width-2*x,height-2*y);
            }
            Uniform3f(lens,width*.5f,height*.5f,radius);
            Uniform1f(scale,.62f/zoom);
            Disable(depth_test);
            Uniform1i(mode,2);
            batch(triangles,0,3);
            Enable(depth_test);
            Uniform1i(mode,1);
            batch(triangles,0,vertices);
            drawProps(at,.62f/zoom,false);
            for(auto& [key,tile]:scenery) {
                if(tile.use==(radius>0 ? island::ViewUse::surround : island::ViewUse::lens)) continue;
                float slope=.62f/zoom*(radius>0 ? (radius+2)*2/height : 1.f);
                if(!tile.bounds.visible(at,look,axis,slope,radius>0 ? 1.f : float(width)/height)) continue;
                counters.pageTriangles[key.width ? key.layer : 3]+=(radius>0 ? tile.count : tile.wide)/3;
                BindVertexArray(tile.array);
                drawPage(tile,radius<=0);
            }
            BindVertexArray(vao);
            drawTrees(radius>0 ? -2 : -1);
            if (present) {
                BindVertexArray(actorVao);
                Uniform1i(mode,1);
                actorLayers(frame.actorSurfaces,unsigned(animated.size()),[&](unsigned first,unsigned count,unsigned image,uint8_t key) {
                    if(image!=model::none) {
                        ActiveTexture(0x84C1);
                        BindTexture(texture,propTextures[image]);
                        BindSampler(1,materialSamplers[key]);
                    }
                    batch(triangles,first,count);
                });
                if(!frame.actorSurfaces.empty()) {
                    BindSampler(1,0);
                    BindTexture(texture,sheet);
                    ActiveTexture(0x84C0);
                }
                BindVertexArray(vao);
            }
            if(countImpacts) {
                Uniform1i(mode,6);
                BindVertexArray(chipVao);
                repeated(triangles,0,12*assets().emitters.impacts.chips,countImpacts);
                BindVertexArray(vao);
            }
            bool plume=volume && smoke.visible(p,zoom,float(width)/height);
            if(assets().volume.enabled || smoke.needsDepth(frame.fx,plume)) {
                // Without a circular PiP mask the heat resolve can read
                // neighbouring pixels outside the full-screen optic.
                bool full=radius<=0 && frame.fx.hot[3]>0;
                captureDepth(width,height,full ? 0 : x,full ? 0 : y);
            }
            if(assets().volume.enabled) {
                // Full-screen optics also need valid reconstruction bounds.
                if(clip!=radius) Uniform3f(lens,width*.5f,height*.5f,clip);
                drawWeather(width,height,x,y);
                if(clip!=radius) Uniform3f(lens,width*.5f,height*.5f,radius);
            }
            if(plume) {
                Disable(depth_test);
                Enable(0x0BE2);
                BlendFunc(1,0x0303); // premultiplied scattering and transmittance
                Uniform1i(mode,10);
                BindVertexArray(airVao);
                repeated(triangles,0,6,int(smoke.cells.size()));
                BindVertexArray(vao);
                Disable(0x0BE2);
                Enable(depth_test);
            }
            if(!sprites.empty()) particles(6,int(sprites.size()));
            if(countImpacts) {
                Uniform1i(mode,6);
                Enable(0x0BE2);
                BlendFunc(0x0302,0x0303);
                DepthMask(0);
                BindVertexArray(chipVao);
                repeated(triangles,EffectFrame::cloudStart,6*assets().emitters.impacts.clouds,countImpacts);
                BindVertexArray(vao);
                DepthMask(1);
                Disable(0x0BE2);
            }
            if(!frame.fx.bursts.empty()) particles(6,int(frame.fx.bursts.size()),true);
            if(clip>0) Disable(0x0C11);
        };
        // Keep the four strongest contributions under overload.
        LightBatch batchLights(frame.fx.lights);
        if(frame.fx.lights.size()>batchLights.position.size()) ++skippedLights;
        Uniform1i(lightCount,batchLights.count);
        if(batchLights.count) {
            Uniform4fv(ignition,batchLights.count,batchLights.position[0].data());
            Uniform4fv(GetUniformLocation(program,"lightTint[0]"),batchLights.count,batchLights.tint[0].data());
        }
        Uniform3f(status,assets().exactAmmo?float(gun.ammo):-1.f,float(gun.reserve),gun.fittings.reflex ? 1.f : 0.f);
        float lowering=std::sin(3.14159265f*gun.reload);
        Uniform1f(lowReady,p.lowered);
        float sway=p.physical.sway(p.supported);
        Uniform3f(deviation,p.shoulderSide(),std::tan(sway),0);
        Uniform3f(pose,p.aim,p.kick,lowering);
        Clear(colour_bit|depth_bit);
        if (!p.observing || pip) view(p.viewScale(),0);
        if (p.observing) {
            // Preserve the unmagnified colour outside the lens. The second
            // projection needs its own depth values, even for the same mesh.
            if (pip) Clear(depth_bit);
            view(Player::zoom,pip ? diameter*.40f : 0);
        }
        if (!frame.local.empty()) {
            auto local=frame.local;
            int lowerCount=frame.lowerCount;
            BindVertexArray(bodyVao);
            BindBuffer(0x8892,bodyBuffer);
            uploadSurface(local,0x88E0);
            Uniform1i(mode,4);
            batch(triangles,0,lowerCount);
            // Keep sleeves and weapon together in front of the carrier.
            if(p.armed && !p.occupied() && !p.crossing.active() && !p.pulling()) Clear(depth_bit);
            batch(triangles,lowerCount,int(local.size())-lowerCount);
            BindVertexArray(vao);
        }
        bool aiming=p.armed && !p.occupied() && !p.crossing.active() && !p.pulling() && !p.turned();
        if(aiming && gun.flash) particles(7,1);
        resolveScene();
        if(p.observing) {
            Uniform1i(mode,3);
            Uniform3f(instrument,frame.bearing,frame.distance,diameter);
            batch(triangles,0,3);
        }
        if(aiming) {
            Uniform1i(mode,5);
            batch(triangles,0,3);
        }
        if (frame.review) {
            if (cachedShots!=gun.shots || cachedScore!=score) {
                panelValid=false;
                Card card(score,gun.shots);
                ActiveTexture(0x84C1);
                TexImage2D(texture,0,0x8051,Card::width,Card::height,0,0x1907,0x1401,card.pixels.data());
                ActiveTexture(0x84C0);
                cachedShots=gun.shots;
                cachedScore=score;
            }
            Disable(depth_test);
            Uniform1i(mode,8);
            batch(triangles,0,3);
        }
        check("Scene");
    }
    void prompt(const InteractionPrompt& p,Vec point,float slide,float progress) {
        ActiveTexture(0x84C1);
        BindTexture(texture,promptTexture);
        if(cachedPrompt!=p) {
            panel.prompt(p);
            TexImage2D(texture,0,0x8058,320,192,0,0x1908,0x1401,panel.pixels.data());
            cachedPrompt=p;
        }
        Disable(depth_test);
        Enable(0x0BE2);
        BlendFunc(0x0302,0x0303);
        Uniform3f(anchor,point.x,point.y,point.z);
        Uniform3f(scroll,slide,progress,p.rows[2]==Action::equipment ? 1.f : 0.f);
        Uniform1i(mode,p.self ? 13 : 12);
        batch(triangles,0,6);
        Disable(0x0BE2);
        BindTexture(texture,sheet);
        ActiveTexture(0x84C0);
        check("Interaction prompt");
    }
    RenderStats stats(bool) const { return totals(); }
    void meter(const Meter& m) {
        ActiveTexture(0x84C1);
        BindTexture(texture,meterTexture);
        if(meterVersion!=m.revision) {
            TexImage2D(texture,0,0x8058,m.width,m.height,0,0x1908,0x1401,m.pixels.data());
            meterVersion=m.revision;
        }
        Disable(depth_test);
        Enable(0x0BE2);
        BlendFunc(0x0302,0x0303);
        Uniform1i(mode,17);
        batch(triangles,0,3);
        Disable(0x0BE2);
        BindTexture(texture,sheet);
        ActiveTexture(0x84C0);
    }
    void blackout() {
        Disable(depth_test);
        Uniform1i(mode,15);
        batch(triangles,0,3);
    }
    void portrait(std::span<const infantry::BodyVertex> mesh,const SelfView& view,
                  const std::array<float,24>& marks,bool upload) {
        BindVertexArray(portraitVao);
        if(upload) {
            BindBuffer(0x8892,portraitBuffer);
            BufferData(0x8892,mesh.size_bytes(),mesh.data(),0x88E0);
        }
        auto frame=view.camera();
        Uniform3f(anchor,frame.x.x,frame.z.x,0);
        Uniform3f(scroll,view.centre,view.scale,0);
        Uniform4fv(injuries,6,marks.data());
        Enable(depth_test);
        Clear(depth_bit);
        Uniform1i(mode,14);
        batch(triangles,0,int(mesh.size()));
        Disable(depth_test);
        BindVertexArray(vao);
        check("Inventory body");
    }
    void inventory(const PanelState& state) {
        // Score and inventory overlays are mutually exclusive on unit 1.
        if(!panelValid || state!=cachedPanel) {
            panel.paint(state);
            ActiveTexture(0x84C1);
            TexImage2D(texture,0,0x8058,state.width,state.height,0,0x1908,0x1401,panel.pixels.data());
            ActiveTexture(0x84C0);
            cachedPanel=state;
            panelValid=true;
            cachedShots=-1;
        }
        Disable(depth_test);
        Enable(0x0BE2);
        BlendFunc(0x0302,0x0303);
        Uniform1i(mode,11);
        batch(triangles,0,3);
        Disable(0x0BE2);
        check("Inventory");
    }
    std::vector<Byte> capture(int width,int height) {
        std::vector<Byte> pixels(std::size_t(width)*height*4);
        ReadPixels(0,0,width,height,0x1908,0x1401,pixels.data());
        check("Readback");
        return pixels;
    }
};
#undef RANGE_CALL
#undef RANGE_FUNCTIONS
} // namespace top::range
