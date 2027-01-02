// Optional offscreen Vulkan diagnostic. Run beside the normal build/ shaders
// and assets/ with the same compiler and libraries as tests/scenic.cpp.
// A level material-26 tile isolates filtering and snow from survey streaming.
// Report red-channel differences in 8-bit units, never frame-rate estimates.
#include "../src/range/vulkan_renderer.hpp"
#include "../src/range/scene.hpp"
#include "../src/range/presentation.hpp"
#include <iostream>
#include "acceptance/terrain_wear.hpp"
using namespace top::range;

int main() try {
    constexpr int w=1920,h=1080;
    gpu::Device device;
    device.offscreen=true;
    bool stable=terrainWearProbe(&device);
    // GR02 material 26. Hold the box, lighting and crop fixed across a
    // 0.2 mm move. Use the native area-scaled threshold from that review.
    {
        Scene trial(Scene::Empty{});
        trial.quad({-40,0,-40},{40,0,-40},{40,0,40},{-40,0,40},{1,1,1},26);
        trial.box(-.9f,0,12.8f,.7f,1.2f,.55f,0x465562,true,17);
        Presentation draw(&device,trial.world,trial.collision,trial.mesh);
        Player p;
        p.pitch=-.42f;
        auto frame=[&](float z) {
            p.feet.z=z;
            draw.draw(p,w,h,false,{},{},false,{},false);
            return draw.capture(w,h);
        };
        auto start=frame(15.9999f),end=frame(16.0001f);
        int changed=0;
        for(int y=36;y<870;++y) for(int x=75;x<1845;++x) {
            int index=4*(w*y+x);
            changed+=std::abs(int(start[index])-end[index])>=3;
        }
        std::cout<<"16 m seam pixels="<<changed<<std::endl;
        stable&=changed<540;
    }
    for(float origin:{0.f,-8199.f}) {
        Scene trial(Scene::Empty{});
        trial.quad({origin-80,0,-80},{origin+80,0,-80},{origin+80,0,80},{origin-80,0,80},{1,1,1},26);
        Presentation draw(&device,trial.world,trial.collision,trial.mesh);
        Player p;
        p.eye=0;
        Lighting light{};
        auto frame=[&](float yaw) {
            p.yaw=yaw;
            draw.draw(p,w,h,false,{},{},false,{},false,{},nullptr,nullptr,{},nullptr,nullptr,light);
            return draw.capture(w,h);
        };
        // Compare the same world points through a normal view and a 4x
        // lens at the Kuusela easting, where float coordinates are coarse.
        auto sample=[&](const auto& pixels,Vec point) {
            Vec d=point-p.camera();
            float scale=.5f*h*p.viewScale()/(.62f*infantry::dot(d,p.gaze()));
            float u=.5f*w-.5f+scale*infantry::dot(d,p.earAxis());
            float v=.5f*h-.5f+scale*infantry::dot(d,p.gazeUp());
            int i=int(u),j=int(v);
            if(i<0 || i>=w-1 || j<0 || j>=h-1) throw std::runtime_error("Sample outside probe");
            float x=u-i,y=v-j;
            auto red=[&](int a,int b){return pixels.at(4*(w*b+a));};
            return (1-y)*((1-x)*red(i,j)+x*red(i+1,j))+y*((1-x)*red(i,j+1)+x*red(i+1,j+1));
        };
        if(origin!=0) for(float zoom:{1.f,4.f}) {
            p.pitch=-.78f;
            p.focusZoom=zoom;
            p.feet={origin,1,17};
            auto ref=frame(0);
            for(float angle:{.00076f,.055f}) {
                auto next=frame(angle);
                double delta=0,contrast=0;
                for(int i=0;i<64;i++) for(int j=0;j<64;j++) {
                    Vec point={origin+float(i-32)*.006f,0,16+float(j-32)*.007f};
                    p.yaw=0;
                    float before=sample(ref,point);
                    p.yaw=angle;
                    float after=sample(next,point);
                    delta+=std::abs(before-after);
                    contrast+=std::abs(after-sample(next,point+Vec{.04f,0,0}));
                }
                // Keep the same 1.5 level drift guard as lightingProbe.
                // A blank or blurred frame must not pass just by being stable.
                stable&=delta/4096<1.5 && contrast/4096>1;
                std::cout<<"X="<<origin<<" zoom="<<zoom<<" yaw="<<angle<<" reprojection="<<delta/4096
                         <<" detail="<<contrast/4096<<std::endl;
            }
        }
        if(origin==0) for(int threshold:{20,46}) {
            // At 4x the central 100x100 px are within 0.010 m of the
            // nominal distance. Cross the threshold and both controls twice.
            p.pitch=-infantry::pi*.5f;
            p.focusZoom=4;
            p.feet={4.35f,threshold-.045f,-11.4f};
            auto climate=std::make_shared<WeatherLayout>();
            climate->initialMoisture=0;
            climate->build(6000,0,0,[](float,float){return 0.f;},
                           [](float,float){return std::pair{0.f,0.f};});
            Weather weather;
            weather.begin(climate);
            light.conditions(weather);
            // A downward-wound static tile must still catch snow. Guard
            // against an apparently stable transition caused by losing it.
            auto dry=frame(0);
            for(auto& cell:weather.cells) cell.snow=(threshold==20 ? 240 : 40)/climate->snowRatio;
            light.conditions(weather);
            auto last=frame(0);
            for(int i:{-1,1,3,1,-1,-3}) {
                p.feet.y=threshold+.015f*i;
                auto current=frame(0);
                int count=0,sum=0,high=0,gain=0;
                for(int j=h/2-50;j<h/2+50;j++)for(int k=w/2-50;k<w/2+50;k++) {
                    int idx=4*(w*j+k);
                    int d=std::abs(int(current.at(idx))-last.at(idx));
                    gain+=int(current.at(idx))-dry.at(idx);
                    sum+=d;
                    count+=d>=3;
                    high=std::max(d,high);
                }
                // A discontinuity affected thousands of samples. Allow
                // isolated quantisation noise in an otherwise stable region.
                stable&=count<100 && sum<10000 && gain>10*10000;
                std::cout<<"snow="<<threshold<<"m end="<<p.feet.y<<" gainR="<<gain/10000.<<" delta="<<sum/10000.
                         <<" max="<<high<<" changed>=3="<<count<<std::endl;
                last=std::move(current);
            }
        }
    }
    return stable ? 0 : 1;
} catch(std::exception& e) {
    std::cerr<<"FAIL "<<e.what()<<"\n";
    return 1;
}
