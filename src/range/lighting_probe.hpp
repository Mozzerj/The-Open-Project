// windows.cpp and range_gl.cpp use this file to compare rendered surfaces under controlled lighting and camera changes.
// It uses scene.hpp to build the selected terrain, collision geometry and initial objects.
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
    Player p;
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

    for(int material:{0,16,26,19}) {
        Scene trial(Scene::Empty{});
        Vec tint=material==26 ? Vec{1,1,1} : Vec{.45f,.45f,.45f};
        trial.quad({-40,0,-40},{40,0,-40},{40,0,40},{-40,0,40},tint,float(material));
        trial.box(-.9f,0,12.8f,.7f,1.2f,.55f,0x465562,true,17);
        Presentation draw(resolve,trial.world,trial.collision,trial.mesh);
        p=Player{};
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
        bool contrast=true;
        if(material==0) {
            // At noon the box casts toward +X and -Z. Keep the receiver
            // and control fixed while the eye turns and crosses map texels.
            constexpr Vec receiver{0,0,12.33f},control{1,0,12.33f};
            float darkest=255,brightest=0,minimumContrast=255;
            auto checkShadow=[&](const auto& pixels) {
                float shade=sample(pixels,receiver);
                darkest=std::min(darkest,shade);
                brightest=std::max(brightest,shade);
                minimumContrast=std::min(minimumContrast,sample(pixels,control)-shade);
            };
            p.yaw=0;
            checkShadow(fixed);
            p.yaw=.22f;
            checkShadow(rotated);
            p.feet.x=.65f;
            checkShadow(frame(15.8f,-.18f));
            contrast=minimumContrast>25 && brightest-darkest<4;
            std::cout<<"Lighting shadow spread="<<brightest-darkest<<" contrast="<<minimumContrast
                     <<(contrast ? " PASS" : " REVIEW")<<std::endl;
        }
        if(material==19) {
            for(float yaw:{0.f,.22f}) {
                p.yaw=yaw;
                auto& pixels=yaw==0 ? fixed : rotated;
                float line=sample(pixels,{0,0,12});
                float beside=sample(pixels,{.15f,0,12});
                contrast&=line>beside+7;
                std::cout<<"Survey yaw="<<yaw<<" stripe="<<line<<" adjacent="<<beside<<std::endl;
            }
        }
        bool ok=contrast && wall>48 && wall<90 && floor>65 && floor<155 && changes<60 && delta<1.5f;
        stable&=ok;
        std::cout<<"Lighting probe material="<<material<<" wall_R="<<wall<<" floor_R="<<floor
                 <<" seam_pixels="<<changes<<" turn_mean="<<delta<<(ok ? " PASS" : " REVIEW")<<std::endl;
    }
    // The isolated mean above misses narrow flickering stripes. Track
    // individual points across the stripe in the actual range as well.
    {
        Scene grid(Scene::Layout::grid);
        Presentation scene(resolve,grid.world,grid.collision,grid.mesh);
        p=Player{};
        p.feet={-50.53f,0,19.8f};
        p.pitch=-.19f;
        std::array<float,81> low{},high{};
        low.fill(255);
        for(int turn=-4;turn<=4;++turn) {
            p.yaw=3.04f+turn*.09f;
            scene.draw(p,w,h,false,{}, {},false,{},false);
            auto pixels=scene.capture(w,h);
            for(int j=0;j<81;++j) {
                float red=sample(pixels,{-51,0,30+(j-40)*.01f});
                low[j]=std::min(low[j],red);
                high[j]=std::max(high[j],red);
            }
        }
        float spread=0;
        for(int j=0;j<81;++j) spread=std::max(spread,high[j]-low[j]);
        bool steady=spread<2.5f && high[40]>low[0]+1;
        std::cout<<"Survey turn spread="<<spread<<" centre="<<high[40]<<" beside="<<low[0]
                 <<(steady ? " PASS" : " REVIEW")<<std::endl;

        // Fixed on-foot view matching the owner's report, with the truck,
        // first-person weapon and a real obstacle casting onto the lane.
        Truck parked;
        p.feet={-.53f,0,19.8f};
        p.yaw=3.04f;
        p.armed=true;
        scene.draw(p,w,h,true,{20,60,0,0,0}, {},false,{},true,{},nullptr,nullptr,{},&parked);
        auto shot=scene.capture(w,h);
        auto patch=[&](int x,int y){
            int sum=0;
            for(int j=-2;j<=2;++j) for(int i=-2;i<=2;++i)
                sum+=shot[4*((h-1-y+j)*w+x+i)];
            return sum/25;
        };
        int rear=patch(92,165),side=patch(225,163),wall=patch(525,165);
        int shade=patch(422,190),sun=patch(423,201),sight=patch(442,284);
        bool lit=rear>45 && side>rear+18 && side<130 && wall>43 && wall<80 &&
                 sun>shade+23 && shade>55 && sun<148 && sight>20 && sight<95;
        std::cout<<"Lighting truck rear="<<rear<<" side="<<side<<" wall="<<wall
                 <<" shadow="<<shade<<" concrete="<<sun<<" sight="<<sight
                 <<(lit ? " PASS" : " REVIEW")<<std::endl;
        stable&=lit && steady;

        // Approach the same painted door panel as in the Windows recording.
        // Its centre stays between the ribs, below the white identification plate.
        p=Player{};
        p.yaw=infantry::pi;
        int minimum=255,maximum=0;
        std::cout<<"Lighting container green";
        for(float metres:{3.6f,1.8f,.9f,.45f}) {
            p.feet={-8.46f,0,21.95f-metres};
            scene.draw(p,w,h,false,{}, {},false,{},false);
            auto pixels=scene.capture(w,h);
            int sum=0;
            for(int y=h/2-3;y<h/2+3;++y) for(int x=w/2-3;x<w/2+3;++x)
                sum+=pixels[4*(y*w+x)+1];
            int green=sum/36;
            minimum=std::min(minimum,green);
            maximum=std::max(maximum,green);
            std::cout<<" "<<metres<<"m="<<green;
        }
        bool consistent=minimum>55 && maximum<105 && maximum-minimum<12;
        std::cout<<(consistent ? " PASS" : " REVIEW")<<std::endl;
        stable&=consistent;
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
