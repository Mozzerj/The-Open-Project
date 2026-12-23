#pragma once
#include "rifle.hpp"
#include "card.hpp"
#include "first_person.hpp"
#include "shaders.hpp"
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>

// Small OpenGL 3.3 dispatch table. The host supplies current-context symbols.
namespace top::range {
using UInt = unsigned;
using Byte = unsigned char;
#ifdef _WIN32
#define RANGE_CALL __stdcall
#else
#define RANGE_CALL
#endif
#define RANGE_FUNCTIONS(F) \
 F(const Byte*,GetString,UInt) F(UInt,GetError) \
 F(void,Viewport,int,int,int,int) F(void,Enable,UInt) F(void,Disable,UInt) \
 F(void,BlendFunc,UInt,UInt) F(void,DepthMask,Byte) \
 F(void,Clear,UInt) F(void,DrawArrays,UInt,int,int) \
 F(UInt,CreateShader,UInt) F(void,ShaderSource,UInt,int,const char* const*,const int*) \
 F(void,CompileShader,UInt) F(void,GetShaderiv,UInt,UInt,int*) \
 F(void,GetShaderInfoLog,UInt,int,int*,char*) F(void,DeleteShader,UInt) \
 F(UInt,CreateProgram) F(void,AttachShader,UInt,UInt) F(void,LinkProgram,UInt) \
 F(void,GetProgramiv,UInt,UInt,int*) F(void,GetProgramInfoLog,UInt,int,int*,char*) \
 F(void,UseProgram,UInt) F(int,GetUniformLocation,UInt,const char*) \
 F(void,Uniform3fv,int,int,const float*) F(void,ActiveTexture,UInt) \
 F(void,Uniform1i,int,int) F(void,Uniform1f,int,float) F(void,Uniform3f,int,float,float,float) \
 F(void,GenVertexArrays,int,UInt*) F(void,BindVertexArray,UInt) \
 F(void,GenBuffers,int,UInt*) F(void,BindBuffer,UInt,UInt) \
 F(void,BufferData,UInt,std::ptrdiff_t,const void*,UInt) \
 F(void,VertexAttribPointer,UInt,int,UInt,Byte,int,const void*) F(void,EnableVertexAttribArray,UInt) \
 F(void,GenTextures,int,UInt*) F(void,BindTexture,UInt,UInt) F(void,TexParameteri,UInt,UInt,int) \
 F(void,TexImage2D,UInt,int,int,int,int,int,UInt,UInt,const void*) \
 F(void,GenFramebuffers,int,UInt*) F(void,BindFramebuffer,UInt,UInt) \
 F(void,FramebufferTexture2D,UInt,UInt,UInt,UInt,int) F(UInt,CheckFramebufferStatus,UInt) \
 F(void,DrawBuffer,UInt) F(void,ReadBuffer,UInt) \
 F(void,ReadPixels,int,int,int,int,UInt,UInt,void*) \
 F(void,DeleteTextures,int,const UInt*) F(void,DeleteBuffers,int,const UInt*) \
 F(void,DeleteFramebuffers,int,const UInt*) F(void,DeleteVertexArrays,int,const UInt*) \
 F(void,DeleteProgram,UInt)

class Renderer {
#define DECLARE(ret,name,...) ret (RANGE_CALL *name)(__VA_ARGS__) = nullptr;
    RANGE_FUNCTIONS(DECLARE)
#undef DECLARE
    const Sight& sight;
    const World& world;
    UInt sheet{},actorVao{},actorBuffer{};
    infantry::Model patrol{true},guard{false};
    infantry::FirstPerson body{patrol};
    UInt bodyVao{},bodyBuffer{};
    std::vector<infantry::BodyVertex> animated,local;
    infantry::Depot lastPose{};
    bool poseUploaded=false;
    void layout(int stride=sizeof(Vertex)) {
        for (UInt i=0;i<3;++i) {
            VertexAttribPointer(i,i==2?1:3,0x1406,0,stride,
                                reinterpret_cast<void*>(i*3*sizeof(float)));
            EnableVertexAttribArray(i);
        }
    }
    void bodyLayout() {
        using infantry::BodyVertex;
        layout(sizeof(BodyVertex));
        VertexAttribPointer(3,3,0x1406,0,sizeof(BodyVertex),
                            reinterpret_cast<void*>(offsetof(BodyVertex,pattern)));
        EnableVertexAttribArray(3);
    }
    void updateActors(const infantry::Depot& depot) {
        if (poseUploaded && depot==lastPose) return;
        animated.clear();
        patrol.skin(depot.units[0].pose(),animated);
        guard.skin(depot.units[1].pose(),animated);
        BindBuffer(0x8892,actorBuffer);
        BufferData(0x8892,animated.size()*sizeof(infantry::BodyVertex),animated.data(),0x88E0);
        lastPose=depot;
        poseUploaded=true;
    }
    int hitCount{},hitList{},cachedShots=-1;
    Score cachedScore{};
    int pose{},strike{},status{},lowReady{},ignition{};
    int scale{},instrument{},lens{},effects{};
    UInt program{}, vao{}, buffer{}, shadow{}, fbo{};
    int vertices{}, mode{}, eye{}, aspect{}, direction{}, lateral{};
    static constexpr UInt texture=0x0DE1, framebuffer=0x8D40, depth_test=0x0B71;
    static constexpr UInt triangles=4, depth_bit=0x100, colour_bit=0x4000;

    void check(const char* phase) {
        if (auto code=GetError()) throw std::runtime_error(std::string(phase)+" GL error "+std::to_string(code));
    }
    void compile(UInt kind,const char* code) {
        auto shader=CreateShader(kind);
        ShaderSource(shader,1,&code,nullptr);
        CompileShader(shader);
        int ok=0;
        GetShaderiv(shader,0x8B81,&ok);
        if (!ok) {
            char log[4096]{};
            GetShaderInfoLog(shader,sizeof(log),nullptr,log);
            throw std::runtime_error(std::string("Shader compile: ")+log);
        }
        AttachShader(program,shader);
        DeleteShader(shader);
    }
    void bake() {
        GenTextures(1,&shadow);
        BindTexture(texture,shadow);
        TexImage2D(texture,0,0x81A6,2048,2048,0,0x1902,0x1405,nullptr);
        for (UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2601); // linear
        for (UInt key:{0x2802,0x2803}) TexParameteri(texture,key,0x812F); // clamp
        TexParameteri(texture,0x884C,0x884E); // depth comparison
        BindTexture(texture,0);
        GenFramebuffers(1,&fbo);
        BindFramebuffer(framebuffer,fbo);
        FramebufferTexture2D(framebuffer,0x8D00,texture,shadow,0);
        DrawBuffer(0);
        ReadBuffer(0);
        if (CheckFramebufferStatus(framebuffer)!=0x8CD5)
            throw std::runtime_error("Shadow framebuffer incomplete");
        Viewport(0,0,2048,2048);
        Enable(depth_test);
        Clear(depth_bit);
        Uniform1i(mode,0);
        DrawArrays(triangles,0,vertices);
        BindFramebuffer(framebuffer,0);
        BindTexture(texture,shadow);
        check("Shadow pass");
    }

public:
    template<class Resolver>
    Renderer(Resolver resolve,const Scene& scene,const Sight& geometry)
        : sight(geometry),world(scene.world) {
        const auto& mesh=scene.mesh;
#define LOAD(ret,name,...) name=reinterpret_cast<decltype(name)>(resolve("gl" #name)); \
        if (!name) throw std::runtime_error("OpenGL 3.3 required, missing gl" #name);
        RANGE_FUNCTIONS(LOAD)
#undef LOAD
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
        lowReady=GetUniformLocation(program,"lowReady");
        effects=GetUniformLocation(program,"effects");
        pose=GetUniformLocation(program,"pose");
        ignition=GetUniformLocation(program,"ignition");
        strike=GetUniformLocation(program,"strike");
        status=GetUniformLocation(program,"status");
        lens=GetUniformLocation(program,"lens");
        scale=GetUniformLocation(program,"halfFovTan");
        instrument=GetUniformLocation(program,"instrument");
        mode=GetUniformLocation(program,"mode");
        eye=GetUniformLocation(program,"eye");
        direction=GetUniformLocation(program,"forwardDir");
        lateral=GetUniformLocation(program,"rightDir");
        aspect=GetUniformLocation(program,"aspect");
        Uniform1i(GetUniformLocation(program,"shadowMap"),0);
        hitCount=GetUniformLocation(program,"hitCount");
        hitList=GetUniformLocation(program,"hits[0]");
        Uniform1i(GetUniformLocation(program,"sheet"),1);
        GenTextures(1,&sheet);
        ActiveTexture(0x84C1);
        BindTexture(texture,sheet);
        for (UInt key:{0x2800,0x2801}) TexParameteri(texture,key,0x2601);
        for (UInt key:{0x2802,0x2803}) TexParameteri(texture,key,0x812F);
        ActiveTexture(0x84C0);
        GenVertexArrays(1,&vao);
        BindVertexArray(vao);
        GenBuffers(1,&buffer);
        BindBuffer(0x8892,buffer);
        vertices=int(mesh.size());
        BufferData(0x8892,vertices*sizeof(Vertex),mesh.data(),0x88E4);
        static_assert(sizeof(Vertex)==7*sizeof(float));
        layout();
        GenVertexArrays(1,&bodyVao);
        BindVertexArray(bodyVao);
        GenBuffers(1,&bodyBuffer);
        BindBuffer(0x8892,bodyBuffer);
        bodyLayout();
        GenVertexArrays(1,&actorVao);
        BindVertexArray(actorVao);
        GenBuffers(1,&actorBuffer);
        BindBuffer(0x8892,actorBuffer);
        bodyLayout();
        BindVertexArray(vao);
        bake();
    }
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;
    ~Renderer() {
        UseProgram(0);
        DeleteFramebuffers(1,&fbo);
        DeleteTextures(1,&sheet);
        DeleteTextures(1,&shadow);
        DeleteVertexArrays(1,&bodyVao);
        DeleteBuffers(1,&bodyBuffer);
        DeleteVertexArrays(1,&actorVao);
        DeleteBuffers(1,&actorBuffer);
        DeleteVertexArrays(1,&vao);
        DeleteBuffers(1,&buffer);
        DeleteProgram(program);
    }
    void draw(const Player& p,int width,int height,bool pip=true,const Rifle& gun={},
              const Score& score={},bool review=false,const infantry::Depot* depot=nullptr,bool showBody=true,const Effects* events=nullptr) {
        if (width<=0 || height<=0) return;
        static_assert(sizeof(Vec)==3*sizeof(float) && Score::maxShots==80);
        Uniform1i(hitCount,score.count);
        if (score.count) Uniform3fv(hitList,score.count,&score.hits.front().x);
        bool present=depot && depot->active;
        if (present) updateActors(*depot);
        auto at=p.camera();
        auto axis=p.viewRight();
        auto look=p.look();
        Viewport(0,0,width,height);
        Uniform3f(eye,at.x,at.y,at.z);
        Uniform3f(direction,look.x,look.y,look.z);
        Uniform3f(lateral,axis.x,axis.y,axis.z);
        Uniform1f(aspect,float(width)/height);
        const float diameter=float(std::min(width,height));
        auto particles=[&](int pass,int count) {
            constexpr UInt blend=0x0BE2;
            Enable(blend);
            BlendFunc(0x0302,0x0303); // source alpha, one minus source alpha
            DepthMask(0);
            Uniform1i(mode,pass);
            DrawArrays(triangles,0,count*6);
            DepthMask(1);
            Disable(blend);
        };
        auto view=[&](float zoom,float radius) {
            Uniform3f(lens,width*.5f,height*.5f,radius);
            Uniform1f(scale,.62f/zoom);
            Disable(depth_test);
            Uniform1i(mode,2);
            DrawArrays(triangles,0,3);
            Enable(depth_test);
            Uniform1i(mode,1);
            DrawArrays(triangles,0,vertices);
            if (present) {
                BindVertexArray(actorVao);
                Uniform1i(mode,9);
                DrawArrays(triangles,0,int(animated.size()));
                Uniform1i(mode,1);
                DrawArrays(triangles,0,int(animated.size()));
                BindVertexArray(vao);
            }
            if(events) for(const auto& e:*events) {
                float age=events->age(e);
                if(e.type==Effect::body || age>=(e.type==Effect::blast ? 6.f : 1.2f)) continue;
                Uniform3f(strike,e.point.x,e.point.y,e.point.z);
                Uniform3f(effects,float(e.born%977),age,float(e.type));
                particles(6,e.type==Effect::blast ? 228 : 27);
            }
            Uniform3f(effects,gun.flashTicks()*.25f,0,0);
        };
        float flash=0;
        Vec light{};
        if(events) for(const auto& e:*events) {
            float age=events->age(e);
            if(e.type==Effect::blast && age<.25f) {
                light=e.point;
                flash=std::exp(-age*24);
            }
        }
        Uniform3f(ignition,light.x,light.y,light.z);
        Uniform3f(status,float(gun.ammo),float(gun.reserve),flash);
        float lowering=std::sin(3.14159265f*gun.loading/Rifle::reloadTime);
        Uniform1f(lowReady,p.lowered);
        Uniform3f(pose,p.aim,p.kick,lowering);
        Clear(colour_bit|depth_bit);
        if (!p.observing || pip) view(1+p.sightAlignment()*.55f,0);
        if (p.observing) {
            // Preserve the unmagnified colour outside the lens. The second
            // projection needs its own depth values, even for the same mesh.
            if (pip) Clear(depth_bit);
            view(Player::zoom,pip ? diameter*.40f : 0);
            Disable(depth_test);
            Uniform1i(mode,3);
            float range=sight.measure(p);
            if(present) {
                auto contact=depot->trace(at,look,range<0 ? 500.f : range,.08f);
                if(contact.index>=0) range=contact.distance;
            }
            Uniform3f(instrument,float(bearing(p.yaw)),range,float(std::min(width,height)));
            DrawArrays(triangles,0,3);
        }
        if (showBody && !p.observing) {
            int lowerCount=body.build(patrol,world,p,gun,local);
            BindVertexArray(bodyVao);
            BindBuffer(0x8892,bodyBuffer);
            BufferData(0x8892,local.size()*sizeof(infantry::BodyVertex),local.data(),0x88E0);
            Uniform1i(mode,4);
            DrawArrays(triangles,0,lowerCount);
            // Keep sleeves and weapon together in front of the carrier.
            if(p.armed) Clear(depth_bit);
            DrawArrays(triangles,lowerCount,int(local.size())-lowerCount);
            BindVertexArray(vao);
        }
        if (p.armed) {
            if (gun.flashTicks()) particles(7,1);
            Disable(depth_test);
            Uniform1i(mode,5);
            DrawArrays(triangles,0,3);
        }
        if (review) {
            if (cachedShots!=gun.shots || cachedScore!=score) {
                Card card(score,gun.shots);
                ActiveTexture(0x84C1);
                TexImage2D(texture,0,0x8051,Card::width,Card::height,0,0x1907,0x1401,card.pixels.data());
                ActiveTexture(0x84C0);
                cachedShots=gun.shots;
                cachedScore=score;
            }
            Disable(depth_test);
            Uniform1i(mode,8);
            DrawArrays(triangles,0,3);
        }
        check("Scene");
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
