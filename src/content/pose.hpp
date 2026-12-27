// Renderers sample immutable TOP2 clips into a frame-local joint palette.
// Gameplay poses, action timing and anatomical queries remain independent.
#pragma once
#include "model.hpp"
#include <stdexcept>

namespace top::model {
using Q=std::array<float,4>;
using Rows=std::array<Q,3>;
inline Matrix product(const Matrix& a,const Matrix& b) {
    Matrix result{};
    for(int j=0;j<16;j+=4) for(int k=0;k<4;k++)
        for(int i=0;i<4;i++) result[j+i]+=a[4*k+i]*b[j+k];
    return result;
}
inline Q normalise(Q q) {
    float len=0;
    for(float x:q) len+=x*x;
    if(!(len>1e-16f)) return {0,0,0,1};
    float inverse=1/std::sqrt(len);
    for(float& x:q) x*=inverse;
    return q;
}
inline Q blend(Q a,Q b,float f,bool rotation) {
    float left=1-f,right=f;
    if(rotation) {
        float d=0;
        for(int i=0;i<4;i++) d+=a[i]*b[i];
        if(d<0) {d=-d;for(float& x:b) x=-x;}
        if(d<.9995f) {
            float angle=std::acos(d),inv=1/std::sin(angle);
            left=std::sin((1-f)*angle)*inv;right=std::sin(f*angle)*inv;
        }
    }
    for(int i=0;i<4;i++) a[i]=a[i]*left+b[i]*right;
    return rotation ? normalise(a) : a;
}
inline Q sampleChannel(const Channel& channel,float time) {
    bool rotation=channel.path==2,cubic=channel.interpolation==2;
    auto read=[&](size_t index,int section=1){
        Q q{};
        size_t n=rotation?4:3;
        std::copy_n(channel.values.begin()+(cubic?index*3+section:index)*n,n,q.begin());
        return q;
    };
    auto& t=channel.times;
    auto j=size_t(std::upper_bound(t.begin(),t.end(),time)-t.begin());
    auto a=read(j?j-1:0);
    if(!j || j==t.size() || channel.interpolation==1) return rotation?normalise(a):a;
    auto b=read(j);
    float dt=t[j]-t[j-1],s=(time-t[j-1])/dt;
    if(!cubic) return blend(a,b,s,rotation);
    auto out=read(j-1,2),in=read(j,0);
    float h=s*s*(3-2*s);
    for(int i=0;i<4;i++) a[i]+=h*(b[i]-a[i])+dt*s*(1-s)*((1-s)*out[i]-s*in[i]);
    return rotation?normalise(a):a;
}
struct Local {
    Q move{},rotate{},scale{};
    explicit Local(const Matrix& m) {
        move={m[12],m[13],m[14],0};
        Matrix r=m;
        for(int i=0;i<3;i++) {
            auto p=&r[4*i];
            scale[i]=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
            if(scale[i]<1e-7f) throw std::runtime_error("Degenerate skeletal transform");
            for(int k=0;k<3;k++) p[k]/=scale[i];
        }
        if((r[1]*r[6]-r[2]*r[5])*r[8]+(r[2]*r[4]-r[0]*r[6])*r[9]+(r[0]*r[5]-r[1]*r[4])*r[10]<0) {
            scale[0]*=-1;
            for(int i=0;i<3;i++) r[i]*=-1;
        }
        float trace=r[0]+r[5]+r[10];
        if(trace>0) rotate={r[6]-r[9],r[8]-r[2],r[1]-r[4],1+trace};
        else {
            int i=r[0]>r[5]?0:1;
            if(r[10]>r[5*i]) i=2;
            int j=(i+1)%3,k=(i+2)%3;
            rotate[i]=1+2*r[5*i]-trace;
            rotate[j]=r[4*j+i]+r[4*i+j];
            rotate[k]=r[4*k+i]+r[4*i+k];
            rotate[3]=r[4*j+k]-r[4*k+j];
        }
        rotate=normalise(rotate);
    }
    Matrix matrix() const {
        auto [x,y,z,w]=rotate;
        Matrix m={1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w),0,
                  2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w),0,
                  2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y),0,move[0],move[1],move[2],1};
        for(int j=0;j<3;j++) for(int i=0;i<3;i++) m[4*j+i]*=scale[j];
        return m;
    }
};
struct Palette {
    std::shared_ptr<const Asset> asset;
    Playback play;
    std::vector<Key> order;
    std::vector<unsigned char> mask;
    std::vector<Local> rest,local;
    std::vector<Matrix> world;
    std::vector<Rows> rows;
    double last=-1;float durations[2]{};
    explicit Palette(const Instance& item):asset(item.asset),play(item.motion) {
        auto& a=*asset;
        if(a.skins.empty()) return;
        size_t count=0;
        for(auto& skin:a.skins) count+=skin.joints.size();
        if(count>256) throw std::runtime_error("Split visual rigs above 256 palette joints");
        rows.resize(count);world.resize(a.nodes.size());mask.resize(a.nodes.size());
        std::vector<bool> done(a.nodes.size());
        auto visit=[&](auto&& self,Key n)->void {
            if(done[n]) return;
            auto parent=a.nodes[n].parent;
            if(parent!=none) self(self,parent);
            mask[n]=play.mask==none || n==play.mask || (parent!=none && mask[parent]);
            order.push_back(n);done[n]=true;
        };
        for(Key i=0;i<a.nodes.size();i++) {
            rest.emplace_back(a.nodes[i].local);
            visit(visit,i);
        }
        local=rest;
        for(unsigned i=0;i<2;i++) {
            auto key=i?play.overlay:play.clip;
            if(key!=none) for(auto& ch:a.clips.at(key).channels)
                durations[i]=std::max(durations[i],ch.times.back());
        }
    }
    bool evaluate(double seconds) {
        if(rows.empty()) return false;
        double t=seconds*play.speed;
        if(t==last || (last>=0 && !durations[0] && !durations[1])) return false;
        last=t;
        local=rest;
        for(unsigned layer=0;layer<2;layer++) {
            auto key=layer?play.overlay:play.clip;
            if(key==none) continue;
            float d=durations[layer],clock=d>0?float(std::fmod(t+play.phase*d,d)):0;
            for(auto& ch:asset->clips[key].channels) {
                if(layer && !mask[ch.node]) continue;
                auto& node=local[ch.node];
                auto& channel=ch.path==1?node.move:ch.path==2?node.rotate:node.scale;
                Q q=sampleChannel(ch,clock);
                channel=layer?blend(channel,q,play.weight,ch.path==2):q;
            }
        }
        for(auto i:order) {
            auto parent=asset->nodes[i].parent;
            auto m=local[i].matrix();
            world[i]=parent==none?m:product(world[parent],m);
        }
        size_t j=0;
        for(auto& skin:asset->skins) for(unsigned i=0;i<skin.joints.size();i++) {
            auto m=product(world[skin.joints[i]],skin.inverseBind[i]);
            for(int k=0;k<3;k++) rows[j][k]={m[k],m[k+4],m[k+8],m[k+12]};
            ++j;
        }
        return true;
    }
};
}
