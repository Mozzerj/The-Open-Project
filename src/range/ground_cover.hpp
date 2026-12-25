// Landscape reuses its page upload path for small vegetation and debris.
// Shared stand data owns solid placements. Grass and individual twigs are visual.
#pragma once
#include "meridia.hpp"

namespace top::range::island {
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
    return std::move(out.mesh);
}
}
