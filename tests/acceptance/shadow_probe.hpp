// range_gl.cpp runs these receiver checks through either offscreen backend.
// One static mesh keeps the colour, contact and night controls independent
// of streaming and animation. No readbacks are used by the player.
#pragma once
#include "../../src/range/scene.hpp"
#include "../../src/range/presentation.hpp"
#include <iostream>
#include <stdexcept>

namespace top::range {
template<class Resolver>
void shadowProbe(Resolver backend) {
    constexpr int w=640,h=360;
    Scene set(Scene::Empty{});
    set.box(-12,-4,-24,8,4,.2f,0x808080);
    set.box(0,4,-24,8,4,.2f,0x808080);
    set.box(12,4,-24,8,4,.2f,0x808080);
    set.box(12,8,-22,8,.25f,4,0x808080);
    set.quad({-40,0,-8},{40,0,-8},{40,0,40},{-40,0,40},{.45f,.45f,.45f});
    set.box(0,0,0,1.8f,1.8f,1.8f,0xa8a8a8,false,0);

    // Align the noon shadow with +X. Vary the block edge by eighths
    // of one light-space texel. The last block is the large control.
    Lighting noon{12};
    Vec sun=noon.sunlight();
    noon.azimuth=std::atan2(-sun.z,-sun.x);
    auto edge=[&](int j){return Vec{.03125f*j/(8*sun.y),0,9+.24f*(j-4)};};
    for(int j=0;j<=8;++j) {
        auto p=edge(j);
        set.box(p.x-.25f,0,p.z,.5f,j<8 ? .025f : .1f,.17f,0x253549,false,17);
    }
    Renderer renderer(backend,set.mesh);
    Player eye;
    eye.eye=0;
    Score score;
    EffectFrame fx;
    auto draw=[&](Lighting sky,const island::Pages* pages=nullptr) {
        RenderFrame frame{eye,{},score,false,false,0,-1,{},{},1,0,fx,sky};
        frame.scenery=pages;
        resetWorkStats();
        renderer.draw(frame,w,h);
        return renderer.capture(w,h);
    };
    auto red=[&](const auto& frame,Vec point) {
        auto d=point-eye.camera();
        float scale=.5f*h/(.62f*infantry::dot(d,eye.gaze()));
        int x=int(.5f*w+scale*infantry::dot(d,eye.earAxis()));
        int y=int(.5f*h+scale*infantry::dot(d,eye.gazeUp()));
        return int(frame.at(4*(x+w*y)));
    };
    eye.feet={.35f,2,9.06f};
    eye.pitch=-1.54f;
    auto contact=draw(noon);
    int low=255,high=0,thin=0,least=255,most=0,control=0;
    for(int j=0;j<=8;++j) {
        auto p=edge(j);
        int bare=red(contact,p+Vec{.35f,0,0});
        low=std::min(low,bare);
        high=std::max(high,bare);
        int shade=bare-red(contact,p+Vec{.009f,0,0});
        if(j==8) control=shade;
        else {
            least=std::min(least,shade);
            most=std::max(most,shade);
            thin+=shade;
        }
    }
    std::cout<<"Bare floor "<<low<<".."<<high<<" thin contact "<<least<<"/"<<thin/8.f<<"/"<<most
             <<" control "<<control<<std::endl;
    if(high-low>5 || control<30 || least<2 || thin<8*12)
        throw std::runtime_error("Lost block contact or false shadow on bare floor");

    // An offscreen page casts into the frame from above the camera.
    // Visibility changes and removal must invalidate depth even without uploads.
    island::Pages pages;
    auto bare=draw(noon,&pages);
    island::PatchKey key{-32,0,32,1};
    auto blocker=std::make_shared<island::Patch>();
    MeshBuilder mesh;
    mesh.box(-5.72f,5,9,1,.25f,1,0x888888);
    blocker->mesh=std::move(mesh.mesh);
    pages[key]=blocker;
    auto shade=draw(noon,&pages);
    Vec target{.4f,0,9};
    if(red(bare,target)-red(shade,target)<30)
        throw std::runtime_error("Missing offscreen terrain caster");
    for(const auto& layer:workStats.shadows)
        if(profiling && (layer.pages.calls!=1 || layer.pages.triangles!=12))
            throw std::runtime_error("Wrong shadow page count");
    pages.split[key]=island::ViewUse::surround;
    if(draw(noon,&pages)!=bare) throw std::runtime_error("Surround parent still casts a shadow");
    pages.split.clear();
    if(draw(noon,&pages)!=shade) throw std::runtime_error("Shared page failed to cast again");
    pages.clear();
    if(draw(noon,&pages)!=bare) throw std::runtime_error("Removed page still casts a shadow");

    // Four 32 m lens leaves replace the eastern 64 m neighbour. The centre
    // tile can omit its skirts only in the wide colour view. All eight
    // shadow leaves still have at least one unequal or missing neighbour.
    using island::PatchKey;
    PatchKey east{64,0,64};
    auto grid=[&](PatchKey k) {
        auto page=std::make_shared<island::Patch>(*island::compilePatch(k,{}));
        page->gridOnly=true;
        pages.emplace(k,page);
    };
    for(auto k:{PatchKey{0,0,64},PatchKey{-64,0,64},PatchKey{0,64,64},PatchKey{0,-64,64},east}) grid(k);
    pages.split[east]=island::ViewUse::surround;
    for(auto k:island::children(east)) {
        grid(k);
        pages.split[k]=island::ViewUse::lens;
    }
    draw(noon,&pages);
    auto farPages=workStats.shadows[1].pages;
    if(profiling && (farPages.calls!=8 || farPages.triangles!=8*island::patchVertices/3))
        throw std::runtime_error("Shadow grid used surround parent or omitted boundary skirts");

    // Translate the eye with the whole wall. Average over the local grain.
    auto wall=[&](float x,float base) {
        eye.feet={x,base+2,-19};
        eye.pitch=0;
        Lighting sky{12};sky.azimuth=infantry::pi;
        auto frame=draw(sky);
        int sum=0;
        for(int y=180;y<270;++y) for(int i=100;i<540;++i) sum+=frame[4*(w*y+i)];
        return float(sum)/(90*440);
    };
    float upper=wall(0,4),lower=wall(-12,-4),covered=wall(12,4);
    std::cout<<"Translated wall "<<upper<<" / "<<lower<<" under canopy "<<covered<<std::endl;
    if(upper<30 || std::abs(upper-lower)>3)
        throw std::runtime_error("Wall colour depends on absolute elevation");
    if(upper-covered<4) throw std::runtime_error("Canopy leaves shaded wall at open-sky brightness");

    // The moon casts the cube's shadow to the right. A nearby flare
    // illuminates the left patch but its radius excludes the right patch.
    eye.feet={0,3,7};
    eye.pitch=-.35f;
    Lighting night{0};
    night.moon.direction=infantry::unit(Vec{-.85f,.66f,-.3f});
    night.moon.light=1;
    auto moon=draw(night);
    auto flare=[&](Vec point,float radius,bool shadows=true) {
        fx.brightestFlare={point,16,{1,1,1},1/(radius*radius)};
        fx.lights={fx.brightestFlare};
        night.finish(fx,eye.camera(),1,shadows);
        return draw(night);
    };
    auto remote=flare({100,80,-100},1);
    if(night.nightCaster.y>0) throw std::runtime_error("Remote flare claimed a shadow map");
    Vec source{-1.5f,4,2.5f};
    auto unblocked=flare(source,5.2f,false);
    auto nearby=flare(source,5.2f);
    fx.lights.clear();
    fx.brightestFlare={};
    night.finish(fx,eye.camera(),1,true);
    auto release=draw(night);
    Vec right{1.65f,0,.5f},left{-2,0,2},front{0,0,1.5f};
    int dark=red(moon,right),lit=red(moon,left);
    std::cout<<"Moon shadow "<<dark<<" / "<<red(remote,right)<<" / "<<red(nearby,right)
             <<" lit "<<lit<<" / "<<red(nearby,left)
             <<" flare shadow "<<red(unblocked,front)<<" / "<<red(nearby,front)<<std::endl;
    if(lit-dark<10 || red(nearby,left)-lit<5 || moon!=remote || moon!=release ||
       std::abs(red(nearby,right)-dark)>1)
        throw std::runtime_error("Flare changed moon shadow beyond its reach or failed to light the floor");
    if(red(unblocked,front)-red(nearby,front)<5)
        throw std::runtime_error("In-range flare failed to cast its own shadow");
}
}
