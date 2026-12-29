// The package compiler fills this immutable weather preset. Each active session
// owns one wind-advected density field shared by sensors and both renderers.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

namespace top::range {
struct VolumeProfile {
    bool enabled{};
    int seed{},steps{};
    float base{},height{},period{},coverage{},extinction{},drift{},range{};
    float mistLevel{},mistHeight{},mistExtinction{},shadow{},scattering{},detail{};
    static constexpr int side=128,levels=32;
    using Field=std::vector<std::uint8_t>;
    std::shared_ptr<const Field> field;
    bool clouds() const {return enabled && coverage>0 && extinction>0;}
    void prepare();
};
}

// Bake smooth tileable noise once when resolving a mission. The red channel
// is the authoritative density. Other channels cache lighting integrals.
#include <algorithm>
#include <cmath>
namespace top::range {
inline void VolumeProfile::prepare() {
    if(!clouds()) {field.reset();return;}
    auto data=std::make_shared<Field>(side*side*levels*4);
    auto curve=[](float x){return x*x*(3-2*x);};
    auto noise=[&](int x,int z,int y,int frequency) {
        auto hash=[&](int i,int j,int k) {
            auto mask=std::uint32_t(frequency-1);
            std::uint32_t v=seed+0x51ed270bu*(i&mask)+0x68bc21ebu*(j&mask)+0x02e5be93u*k;
            v=(v^(v>>16))*0x7feb352du; v=(v^(v>>15))*0x846ca68bu;
            return float((v^(v>>16))>>8)*(1.f/16777216);
        };
        float u=(x+.5f)*(float(frequency)/side),w=(z+.5f)*(float(frequency)/side);
        float h=y*(float(frequency)/(8*levels))+.29f;
        int i=int(u),j=int(w),l=int(h);
        u=curve(u-i);w=curve(w-j);h=curve(h-l);
        auto plane=[&](int k){
            float a=hash(i,j,k),b=hash(i,j+1,k);
            return (a+(hash(i+1,j,k)-a)*u)*(1-w)+(b+(hash(i+1,j+1,k)-b)*u)*w;
        };
        return plane(l)*(1-h)+plane(l+1)*h;
    };
    auto byte=[](float f){return std::uint8_t(std::clamp(f,0.f,1.f)*255+.5f);};
    for(int z=0;z<side;++z) for(int x=0;x<side;++x) {
        float column=0;
        for(int y=levels-1;y>=0;--y) {
            float h=float(y)/(levels-1);
            float coarse=.37f*noise(x,z,y,4)+.24f*noise(x,z,y,8);
            float grain=.19f*noise(x,z,y,16)+.12f*noise(x,z,y,32)+.08f*noise(x,z,y,64);
            float cap=std::min({1.f,h*9,(1-h)*3.5f});
            float density=std::clamp((coarse+grain-.5f+(coverage-.5f)*.86f+.035f-
                                  .24f*(1-cap))*6.f,0.f,1.f)*cap;
            auto at=4*((y*side+z)*side+x);
            (*data)[at]=byte(density);
            (*data)[at+1]=byte(std::exp(-column));
            (*data)[at+2]=byte((grain-.195f)*5+.5f);
            column+=(*data)[at]*(height/(255*(levels-1)))*extinction;
        }
        auto shade=byte(std::exp(-column));
        for(int y=0;y<levels;++y) (*data)[4*((y*side+z)*side+x)+3]=shade;
    }
    field=std::move(data);
}
}
