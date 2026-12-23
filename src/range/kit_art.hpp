#pragma once
#include "gear_models.hpp"
#include "panel_canvas.hpp"

namespace top::range {
class KitArt : public PanelCanvas {
    struct Sample { int x,y; unsigned tint; float coverage; };
    using Image=std::vector<Sample>;
    std::map<std::pair<const Mesh*,bool>,Image> cache;

    // Orthographic studio view. The mesh address identifies an immutable
    // assembly, so changing a mount or pulling the magazine changes the key.
    static Image render(const Mesh& mesh,Item item,int width,int height) {
        using namespace infantry;
        Vec eye{.43f,.35f,1};
        if(item==Item::pack || item==Item::fieldPack) eye={.55f,.28f,-1};
        if(item==Item::rifle) eye={1,.145f,.07f};
        if(item==Item::mag || item==Item::brake || item==Item::reflex) eye={1,.28f,.48f};
        if(item==Item::compass) eye={.25f,1,.35f};
        eye=unit(eye);
        Vec right=unit(cross({0,1,0},eye)),up=cross(eye,right);
        auto project=[&](Vec p){ return Vec{dot(p,right),-dot(p,up),dot(p,eye)}; };
        float l=10,t=10,r=-10,b=-10;
        for(auto& v:mesh) {
            auto p=project(v.pos);
            l=std::min(l,p.x); r=std::max(r,p.x);
            t=std::min(t,p.y); b=std::max(b,p.y);
        }
        constexpr int aa=3;
        int w=width*aa,h=height*aa;
        float scale=std::min((w-6)/(r-l),(h-6)/(b-t));
        auto screen=[&](Vec p) {
            auto v=project(p);
            return Vec{(v.x-(l+r)*.5f)*scale+w*.5f,(v.y-(t+b)*.5f)*scale+h*.5f,v.z};
        };
        std::vector<float> depth(w*h,-10);
        std::vector<Vec> ink(w*h);
        Vec light=unit(up*.9f-right*.56f+eye*.67f);
        for(size_t i=0;i<mesh.size();i+=3) {
            auto a=mesh[i].pos,d=mesh[i+1].pos,e=mesh[i+2].pos;
            Vec o=screen(a),p=screen(d),q=screen(e),u=p-o,v=q-o;
            float area=u.x*v.y-u.y*v.x;
            if(std::abs(area)<.00001f) continue;
            Vec n=unit(cross(d-a,e-a));
            if(dot(n,eye)<0) n=n*(-1);
            float rim=1-std::abs(dot(n,eye));
            Vec colour=mesh[i].colour*(.67f+1.14f*std::max(0.f,dot(n,light)))+
                       Vec{.84f,.94f,1}*(.045f+.22f*rim*rim);
            int lastX=int(std::max({o.x,p.x,q.x})),lastY=int(std::max({o.y,p.y,q.y}));
            for(int y=int(std::min({o.y,p.y,q.y}));y<=lastY;++y)
                for(int x=int(std::min({o.x,p.x,q.x}));x<=lastX;++x) {
                    float dx=x+.5f-o.x,dy=y+.5f-o.y;
                    float m=(dx*v.y-dy*v.x)/area,k=(dy*u.x-dx*u.y)/area;
                    if(m<0 || k<0 || m+k>1) continue;
                    float z=o.z+m*u.z+k*v.z;
                    int j=y*w+x;
                    if(z>=depth[j]) { depth[j]=z; ink[j]=colour; }
                }
        }
        Image image;
        for(int y=0;y<h;y+=aa) for(int x=0;x<w;x+=aa) {
            Vec sum{};
            int count=0;
            for(int j=0;j<aa;++j) for(int i=0;i<aa;++i) {
                int index=(y+j)*w+x+i;
                if(depth[index]>-10) { ++count; sum=sum+ink[index]; }
            }
            if(!count) continue;
            auto channel=[&](float c){ return unsigned(saturate(c/count)*255+.5f); };
            unsigned tint=(channel(sum.x)<<16)|(channel(sum.y)<<8)|channel(sum.z);
            image.push_back({x/aa-width/2,y/aa-height/2,tint,float(count)/(aa*aa)});
        }
        return image;
    }
protected:
    void icon(int x,int y,Item item,const Inventory& kit,bool large=false) {
        auto& mesh=gearModel(item,kit);
        auto [it,fresh]=cache.try_emplace(std::make_pair(&mesh,large));
        if(fresh) it->second=render(mesh,item,large ? 480 : 46,large ? 98 : 44);
        for(auto p:it->second) blend(x+p.x,y+p.y,p.tint,p.coverage);
    }
};
} // namespace top::range
