#pragma once
#include "scene.hpp"
#include "presentation.hpp"

namespace top::range {
// Same off-screen experiment on WGL and EGL, before creating the live client.
// Hold geometry fixed and cross the previous 16 m shadow-origin boundary.
template<class Resolver>
bool lightingProbe(Resolver resolve) {
    constexpr int w=640,h=360;
    bool stable=true;
    for(int material:{0,16,26,19}) {
        Scene trial(Scene::Empty{});
        Vec tint=material==26 ? Vec{1,1,1} : Vec{.45f,.45f,.45f};
        trial.quad({-40,0,-40},{40,0,-40},{40,0,40},{-40,0,40},tint,float(material));
        trial.box(-.9f,0,12.8f,.7f,1.2f,.55f,0x465562,true,17);
        Presentation draw(resolve,trial.world,trial.collision,trial.mesh);
        Player p;
        p.pitch=-.42f;
        auto frame=[&](float z,float yaw) {
            p.feet.z=z; p.yaw=yaw;
            draw.draw(p,w,h,false,{}, {},false,{},false);
            return draw.capture(w,h);
        };
        auto start=frame(15.9999f,0);
        auto end=frame(16.0001f,0);
        int changes=0;
        for(int y=12;y<290;++y) for(int x=25;x<615;++x) {
            int k=4*(x+w*y);
            changes+=std::abs(int(start[k])-end[k])>=3;
        }
        auto sample=[&](auto& pixels,Vec point) {
            Vec d=point-p.camera();
            float scale=.5f*h/(.62f*infantry::dot(d,p.gaze()));
            float u=.5f*w-.5f+scale*infantry::dot(d,p.earAxis());
            float v=.5f*h-.5f+scale*infantry::dot(d,p.gazeUp());
            int i=int(u),j=int(v);
            float x=u-i,y=v-j;
            auto red=[&](int a,int b){return pixels.at(4*(w*b+a));};
            return (1-y)*((1-x)*red(i,j)+x*red(i+1,j))+y*((1-x)*red(i,j+1)+x*red(i+1,j+1));
        };
        auto fixed=frame(17,0);
        float wall=sample(fixed,{-.9f,.6f,13.075f}),floor=sample(fixed,{2,0,12});
        auto rotated=frame(17,.22f);
        float delta=0;
        for(int x=0;x<64;++x) for(int z=0;z<64;++z) {
            Vec q={1.4f+.012f*x,0,11+.015f*z};
            p.yaw=0;
            float before=sample(fixed,q);
            p.yaw=.22f;
            delta+=std::abs(sample(rotated,q)-before);
        }
        delta/=4096;
        if(material==19) {
            for(float yaw:{0.f,.22f}) {
                p.yaw=yaw;
                auto& pixels=yaw==0 ? fixed : rotated;
                float line=sample(pixels,{0,0,12});
                float beside=sample(pixels,{.15f,0,12});
                stable&=line>beside+7;
                std::cout<<"Survey yaw="<<yaw<<" stripe="<<line<<" adjacent="<<beside<<std::endl;
            }
        }
        bool ok=wall>30 && floor>35 && changes<60 && delta<1.5f;
        stable&=ok;
        std::cout<<"Lighting probe material="<<material<<" wall_R="<<wall<<" floor_R="<<floor
                 <<" seam_pixels="<<changes<<" turn_mean="<<delta<<(ok ? " PASS" : " REVIEW")<<std::endl;
    }
    // Measure a fixed patch of road ahead of the actual truck, excluding
    // the vehicle geometry. The camera looks down the beam towards -Z.
    Scene lane(Scene::Empty{});
    lane.quad({-30,0,-30},{30,0,-30},{30,0,30},{-30,0,30},{.45f,.45f,.45f},16);
    Presentation range(resolve,lane.world,lane.collision,lane.mesh);
    Player eye;
    eye.feet={1,0,14};
    eye.pitch=-.42f;
    Truck truck;
    truck.body.pose=infantry::Frame{{1,.89f,18}}.turn(infantry::pi);
    auto level=[&](Lighting light,bool engine=false) {
        truck.running=engine;
        range.draw(eye,w,h,false,{}, {},false,{},false,{},nullptr,nullptr,{},&truck,nullptr,light);
        auto pixels=range.capture(w,h);
        int total=0;
        for(int y=160;y<200;++y) for(int x=300;x<340;++x) total+=pixels[4*(w*y+x)];
        return total/1600;
    };
    int noon=level({12}),dim=level({12,.5f}),evening=level({17.5f});
    int night=level({21}),beam=level({21},true);
    bool pass=noon>dim && noon>evening && evening>night && beam>night+15 && level({12})==noon;
    std::cout<<"Lighting road noon="<<noon<<" half_exposure="<<dim<<" evening="<<evening
             <<" night="<<night<<" headlights="<<beam<<(pass ? " PASS" : " REVIEW")<<std::endl;
    return stable && pass;
}
}
