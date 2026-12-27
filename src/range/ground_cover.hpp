// Landscape reuses its page upload path for small vegetation and debris.
// Shared stand data owns solid placements. Grass and individual twigs are visual.
#pragma once
#include "meridia.hpp"

namespace top::range::island {
// One instance is an entire tuft or piece of litter. Use opaque tapered
// faces so the cost stays proportional to the visible foliage.
enum GroundForm { tuft,shortTuft,frond,root,grit,groundForms };
inline Mesh clumpModel(int form) {
    MeshBuilder out;
    Scatter rng(form,11,302);
    int count=form==tuft ? 11 : form==shortTuft ? 4 : form==frond ? 6 : form==root ? 3 : 5;
    for(int i=0;i<count;++i) {
        float angle=2.4f*i+.65f*rng.next();
        Vec d{std::cos(angle),0,std::sin(angle)},s{d.z,0,-d.x};
        if(form==grit) {
            auto point=[](int j){
                float a=(j%5)*1.256637f;
                return Vec{.12f*std::cos(a),-.018f,.079f*std::sin(a)};
            };
            Vec p=point(i),q=point(i+1),top{.013f,.046f,.018f};
            Vec colour=rgb(0x736e65)*(.76f+.31f*rng.next());
            Vec a=top+(p-top)*.67f,b=top+(q-top)*.67f;
            a.y+=.022f; b.y+=.022f;
            out.quad(p,a,b,q,colour);
            out.tri(a,top,b,colour*1.07f);
        } else if(form==root) {
            Vec tip=d*(.16f+.23f*rng.next());
            out.tri(s*.034f,{0,.057f,0},tip,rgb(0x665238));
            out.tri({0,.057f,0},s*(-.034f),tip,rgb(0x4d412e));
        } else {
            bool wide=form==frond;
            auto base=d*(wide ? .02f : .11f*rng.next());
            auto end=base+d*(.08f+.15f*rng.next())+Vec{0,.11f+.17f*rng.next(),0};
            // Taper bent leaves without extra triangles or alpha textures.
            auto side=s*((wide ? .021f : form==shortTuft ? .014f : .009f)*assets().leafWidth);
            if(wide) {
                Vec mid=(base+end)*.5f+Vec{0,.026f+.052f*rng.next(),0};
                out.tri(base-side,base+side,mid-side,rgb(0x59612b));
                out.tri(mid-side,base+side,end,rgb(0x71793d));
            } else out.tri(base-side,base+side,end,rgb(i%3 ? 0x747b40 : 0x908053));
        }
    }
    for(auto& v:out.mesh) v.material=50;
    return std::move(out.mesh);
}
struct Clump {
    Vec base,rotation;
    int form;
};
using Understory=std::map<std::pair<int,int>,std::vector<Clump>>;
inline std::vector<Clump> scatterClumps(int x,int z) {
    std::vector<Clump> result;
    // Share the same triangular ground interpolation as standHeight, reusing
    // 25 height queries across up to 256 plants on this 8 metre tile.
    float h[5][5];
    for(int j=0;j<5;++j) for(int i=0;i<5;++i) h[j][i]=localNode(x+2*i,z+2*j);
    Scatter rng(x,z,8109);
    for(int k=0;k<256;++k) {
        float u=(k%16+rng.next())*.5f,v=(k/16+rng.next())*.5f;
        float a=x+u,b=z+v,roll=rng.next(),choice=rng.next(),size=.58f+.76f*rng.next(),angle=rng.next()*6.283185f;
        auto rule=habitat(a,b,.09f);
        // Scatter loose stones on unsealed tracks. Allow grass only
        // on opted-in margins and medians. Clear strips stay clear.
        bool track=!rule;
        float grass=0;
        if(track) {
            auto& m=activeMap().plan.ground;
            float wx=a+m.originX,wz=b+m.originZ;
            auto cover=m.at(wx,wz).cover;
            if(cover!=SurfaceType::gravel && cover!=SurfaceType::dirt) continue;
            auto road=m.routes.at(wx,wz);
            if(road.span>=0) {
                auto& s=m.routes.sections[m.routes.spans[road.span].section];
                // Loose stones are displaced towards the margins. Keep the
                // wheel lanes clear of floating, snow-covered grit.
                if(s.tread>0 && m.routes.cut(road,wx,wz)>.008f) continue;
                if(s.grass && (road.distance<s.gauge*.25f || road.distance>s.width*.45f)) {
                    grass=s.grass*(.48f+.52f*grove(a,b,3));
                    if(road.distance>s.width*.45f) size*=1.6f;
                }
            }
            rule=&assets().habitats[m.habitat(wx,wz)];
        }
        if(rule->exclusion || !rule->clumps) continue;
        float patch=grove(a,b,2.8f);
        int form=choice<std::min(.36f,.064f*rule->rocks) ? grit :
                 choice<.064f*rule->rocks+.11f*rule->litter ? root :
                 choice>.99f-.34f*rule->shrubs ? frond : tuft;
        if(track) {
            form=choice<grass ? tuft : grit;
            size*=form==tuft ? .78f : .55f;
        }
        else if(rule->shade>0 || rule->edgeGrowth>0) {
            float shade=rule->shade*(grove(a,b,rule->groveMetres)*.7f+grove(a,b,15)*.3f);
            auto& m=activeMap().plan.ground;
            auto road=m.routes.at(a+m.originX,b+m.originZ);
            patch*=1+rule->edgeGrowth*road.weight;
            if(form==tuft && choice<shade) form=root;
            if(form==tuft) size*=1-.42f*shade;
        }
        if(form==grit) size*=assets().stoneSize;
        float density=form==tuft ? rule->cover : 1.f;
        if((track && roll>std::max(grass,rule->rocks*.27f)) || roll*4>rule->clumps*density*(.14f+1.3f*patch*patch)) continue;
        int i=int(u*.5f),j=int(v*.5f);
        float l=u*.5f-i,r=v*.5f-j;
        float y=h[j][i]*(1-std::max(l,r))+h[j+1][i+1]*std::min(l,r)+
                (l>=r?h[j][i+1]:h[j+1][i])*std::abs(l-r);
        Vec p{a,y-activeMap().plan.ground.initialWear(a,b),b};
        if(!dry(p)) continue;
        p.y-=form==tuft || form==frond ? .024f : .004f;
        result.push_back({p,{size,std::cos(angle),std::sin(angle)},form});
    }
    return result;
}

inline Mesh floorDetail(int i,int j,bool grass) {
    MeshBuilder out;
    if(!grass) {
        for(auto& item:stand(i,j).solids) {
            if(item.form==Form::pine) continue;
            auto b=item.bounds.hi,p=item.centre(),r=b-p;
            if(item.form==Form::timber) {
                Vec along=r.x>r.z ? Vec{r.x,0,0} : Vec{0,0,r.z};
                out.beam(p-along,p+along,.24f,item.colour);
                out.beam(p,p+Vec{.36f,.39f,.23f},.05f,item.colour);
                continue;
            }
            // Irregular buried stones with a weathered shoulder.
            auto point=[&](int k) {
                float angle=(k%8)*.7853982f+p.x;
                return p+Vec{r.x*std::cos(angle),-r.y,r.z*std::sin(angle)};
            };
            Vec cap{p.x+.16f*r.x,b.y,p.z+.13f*r.z};
            for(int k=0;k<8;++k) {
                auto u=point(k),v=point(k+1);
                auto s=cap+(u-cap)*.76f,t=cap+(v-cap)*.76f;
                s.y+=r.y*.83f;t.y+=r.y*.83f;
                out.quad(u,s,t,v,rgb(item.colour));
                out.tri(s,cap,t,rgb(item.colour)*1.12f);
            }
        }
    } else {
        Scatter rng(i,j,1777);
        for(int n=0;n<640;++n) {
            float x=i*64+64*rng.next(),z=j*64+64*rng.next();
            auto h=habitat(x,z,.1f);
            if(!h) continue;
            // Keep the same plant groups on either side of a page seam.
            float patch=grove(x,z,5);
            if(h->reeds>0 && patch>.34f && rng.next()<h->reeds) {
                auto& map=activeMap();
                auto& m=map.plan.ground;
                Vec p{x,standHeight(x,z)-.02f,z};
                float rise=p.y+map.roadLevel-m.level(x+m.originX,z+m.originZ);
                auto wet=m.site(x+m.originX,z+m.originZ).wet;
                if(rise>-.34f && wet>.18f) {
                    float height=(.46f+.96f*wet)*(.68f+.44f*rng.next());
                    // A broken reed bed with interleaved short sedge leaves.
                    // Keep this cosmetic scatter independent of the solid stand.
                    int stems=patch>.58f ? 34 : 15;
                    for(int k=0;k<stems;++k) {
                        float angle=k*2.4f;
                        Vec d{std::cos(angle),0,std::sin(angle)},side{d.z*.024f,0,-d.x*.024f};
                        float spread=.13f+.76f*rng.next();
                        auto base=p+d*spread;
                        base.y-=.045f;
                        side=side*(k%2 ? 1.7f : 1.12f);
                        auto tip=base+Vec{.08f,height*(.45f+.67f*rng.next())*(k%2 ? .57f:1.f),0}+d*(k%2 ? .42f:.09f);
                        out.tri(base-side,base+side,tip,rgb(k%2 ? 0x747739:0x938045));
                        if(k%4==0) out.tri(tip-side,tip+side,tip+Vec{.04f,.17f,0},rgb(0xb79968));
                    }
                    continue;
                }
            }
            bool twig=n<48;
            if(n>=48 && n<184 && patch>.44f && rng.next()<h->shrubs) {
                Vec p{x,standHeight(x,z)-.03f,z};
                if(!dry(p)) continue;
                float extent=.27f+.58f*patch;
                for(int k=0;k<8;++k) {
                    float a=2.4f*k;
                    Vec d{std::cos(a),0,std::sin(a)},side{d.z*.12f,0,-d.x*.12f};
                    Vec tip=p+d*(.55f*extent)+Vec{0,extent*(.35f+.55f*rng.next()),0};
                    auto mid=(p+tip)*.5f;
                    out.tri(p,mid-side,tip,rgb(0x434d26));
                    out.tri(p,tip,mid+side,rgb(0x59632e));
                }
                continue;
            }
            if(n>=184 && n<288 && rng.next()<h->litter) {
                Vec p{x,standHeight(x,z)+.017f,z};
                if(dry(p)) for(int k=0;k<5;++k) {
                    float a=k*2.4f;
                    Vec d{std::cos(a)*.17f,0,std::sin(a)*.17f};
                    out.tri(p+d,p+d*.34f,p+Vec{d.z,.015f,-d.x}*.38f,rgb(k%2 ? 0x746249:0x534737));
                }
                continue;
            }
            if(rng.next()>(twig ? h->wood*.54f : h->cover*patch*.86f)) continue;
            Vec p{x,standHeight(x,z)-.024f,z};
            if(!dry(p)) continue;
            float angle=rng.next()*6.283185f;
            Vec axis{std::cos(angle),0,std::sin(angle)};
            if(twig) {
                auto q=p+axis*(.3f+.65f*rng.next());
                q.y=standHeight(q.x,q.z)+.018f;
                p.y+=.04f;
                out.beam(p,q,.022f,0x514433);
            } else {
                float height=(.11f+.22f*rng.next())*std::min(1.6f,h->cover);
                for(int k=0;k<7;++k) {
                    float a=angle+k*2.4f;
                    Vec dir{std::sin(a),0,std::cos(a)},side{.018f*dir.z,0,-.018f*dir.x};
                    auto base=p+dir*.055f;
                    out.tri(base-side,base+side,base+dir*(height*.54f)+Vec{0,height*(.6f+.4f*rng.next()),0},
                            rgb(k%2 ? 0x86794a : 0x697044));
                }
            }
        }
    }
    // Receiving surfaces share the seasonal litter material. This also
    // gives stones and timber snow caps without a second mesh or draw.
    for(auto& v:out.mesh) if(v.material==0) v.material=17;
    return std::move(out.mesh);
}
}
