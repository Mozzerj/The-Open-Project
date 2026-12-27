// inventory_sheet.hpp uses this file to rasterise inventory previews from the real equipment geometry.
// It uses gear_models.hpp to supply the same local item geometry to inventory and world views.
#pragma once
#include "gear_models.hpp"
#include "panel_canvas.hpp"

namespace top::range {
class KitArt : public PanelCanvas {
    struct Sample { int x,y; unsigned tint; float coverage; };
    using Image=std::vector<Sample>;
    std::map<std::pair<const Mesh*,bool>,Image> cache;

    std::uint64_t iconRevision{};
    // Orthographic studio view. The mesh address identifies an immutable
    // assembly, so changing a mount or pulling the magazine changes the key.
    static Image render(const Mesh& mesh,Item item,int width,int height) {
        using namespace infantry;
        Vec eye{.32f,.22f,1};
        if(item==Item::pack || item==Item::fieldPack) eye={.55f,.28f,-1};
        if(item==Item::rifle) eye={1,.065f,.05f};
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
            Vec colour=mesh[i].colour*(.55f+.92f*std::max(0.f,dot(n,light)))+
                       Vec{.86f,.91f,1}*(.025f+.14f*rim*rim);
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
                if(depth[index]<=-10) continue;
                // Sample the projected depth relief once per cached view.
                // Darken recesses between straps and along panel seams.
                float shade=1;
                int sx=x+i,sy=y+j;
                if(sx>=aa && sy>=aa && sx+aa<w && sy+aa<h) {
                    for(int offset:{-aa,aa,-w*aa,w*aa}) {
                        float rise=(depth[index+offset]-depth[index])*scale;
                        shade-=.118f*saturate((rise-1.5f)/3);
                    }
                }
                Vec pigment=ink[index];
                if(wearable(itemDefaults()[int(item)].socket) || item==Item::helmet) {
                    auto dye=[](unsigned a,unsigned b) {
                        unsigned v=(a*73856093u)^(b*19349663u);
                        v^=v>>13;
                        return float((v*1274126177u)>>24)/255;
                    };
                    shade*=.81f+.24f*dye(sx/11,sy/9)+.21f*dye(sx/5,sy/4);
                }
                sum=sum+pigment*shade;
                ++count;
            }
            if(!count) continue;
            auto channel=[&](float c){ return unsigned(saturate(c/count)*255+.5f); };
            unsigned tint=(channel(sum.x)<<16)|(channel(sum.y)<<8)|channel(sum.z);
            image.push_back({x/aa-width/2,y/aa-height/2,tint,float(count)/(aa*aa)});
        }
        return image;
    }
protected:
    void icon(int x,int y,Item item,const Inventory& kit,bool large=false,int id=-1) {
        if(installed && iconRevision!=installed->revision) {
            cache.clear(); iconRevision=installed->revision;
        }
        auto& mesh=gearModel(item,kit,id);
        auto [it,fresh]=cache.try_emplace(std::make_pair(&mesh,large));
        if(fresh) it->second=render(mesh,item,large ? 450 : 43,large ? 92 : 41);
        for(auto p:it->second) blend(x+p.x,y+p.y,p.tint,p.coverage);
    }
};
} // namespace top::range
