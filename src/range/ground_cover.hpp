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
    // Both grass levels start with the same six blades. Redistribute
    // the total basal width across those six at a distance.
    Scatter rng(form==shortTuft ? tuft : form,11,302);
    int count=form==tuft ? 14 : form==grit ? 5 : form==root ? 0 : 6;
    if(form==root) {
        // One fallen twig with a kink and a fork, embedded at both ends.
        Vec a{-.21f,0,-.045f},b{.018f,.026f,.014f},c{.23f,.004f,-.01f};
        Vec side{0,0,.012f};
        out.quad(a-side,a+side,b+side,b-side,rgb(0x635036));
        out.quad(b-side,b+side,c+side*.4f,c-side*.4f,rgb(0x705b42));
        out.tri(b-side,b+side,{.117f,.009f,.14f},rgb(0x5c4734));
        out.tri(a+side,b-side,{-.14f,.012f,.019f},rgb(0x806439));
    }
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
        } else {
            bool wide=form==frond;
            float reach=rng.next(),vigour=rng.next();
            auto base=d*(wide ? .025f : .022f+.12f*reach);
            float span=wide ? .17f+.21f*reach : .055f+.16f*reach;
            float height=wide ? .09f+.18f*vigour : .17f+.25f*vigour-.09f*reach;
            auto end=base+d*span+s*(.064f*(vigour-reach))+Vec{0,height,0};
            float width=wide ? .014f : form==shortTuft ? .021f : .009f;
            auto side=s*(width*assets().leafWidth);
            auto colour=wide ? rgb(i%2 ? 0x778844 : 0x4f6734) :
                        rgb(i%5==0 ? 0xa49a55 : i%2 ? 0x808f42 : 0x657932);
            if(wide || (form==tuft && i<6)) {
                // Upright at the base, arch outwards from the knee.
                Vec mid=base+(end-base)*.44f+Vec{0,wide ? .135f : .061f,0};
                Vec edge=side*(wide ? 2.2f : .67f);
                out.quad(base-side,base+side,mid+edge,mid-edge,colour);
                out.tri(mid-edge,mid+edge,end,colour);
            } else out.tri(base-side,base+side,end,colour);
        }
    }
    for(auto& v:out.mesh) v.material=form<=frond ? 50.5f : 50.f;
    return std::move(out.mesh);
}
struct Clump {
    Vec base,rotation;
    int form;
};
using Understory=std::map<std::pair<int,int>,std::vector<Clump>>;
// Rounding can reach the next tile at either addition. Repair only those
// candidates. A tile ending at zero also needs the local limit, since
// subtracting its origin from the previous world float rounds back to 8.
inline float clumpPosition(int origin,float& offset) {
    float position=origin+offset,edge=float(origin+8);
    if(position<edge) return position;
    offset=std::min(std::nextafter(8.f,0.f),std::nextafter(edge,float(origin))-origin);
    return origin+offset;
}
inline std::vector<Clump> scatterClumps(int x,int z) {
    std::vector<Clump> result;
    auto& world=activeMap();
    auto origin=world.plan.origin;
    // Share the same triangular ground interpolation as standHeight, reusing
    // 25 height queries across up to 256 plants on this 8 metre tile.
    float h[5][5];
    for(int j=0;j<5;++j) for(int i=0;i<5;++i) h[j][i]=localNode(x+2*i,z+2*j);
    Scatter rng(x,z,8109);
    for(int k=0;k<256;++k) {
        float u=(k%16+rng.next())*.5f,v=(k/16+rng.next())*.5f;
        float a=clumpPosition(x,u),b=clumpPosition(z,v);
        float roll=rng.next(),choice=rng.next(),size=.58f+.76f*rng.next(),angle=rng.next()*6.283185f;
        if(world.sites.bare(a+origin.x,b+origin.z)) continue;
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
        // Use the same broad patches as density. Never redraw candidates or
        // widen the opted-in road median as the surrounding meadow grows.
        if(!track && (form==tuft || form==frond))
            size*=rule->tuftScale*(.67f+.57f*saturate(patch));
        p.y-=form==tuft || form==frond ? .024f : .004f;
        result.push_back({p,{size,std::cos(angle),std::sin(angle)},form});
    }
    return result;
}

// Page vertices already have a float material. Tag living cover with
// height above its own root so wind and burial need no new vertex stream.
inline void blade(Mesh& mesh,Vec a,Vec b,Vec c,Vec colour,float rootY) {
    for(auto point:{a,b,c}) {
        float rise=std::clamp(point.y-rootY,0.f,2.99f);
        mesh.push_back({point,colour,17.25f+rise*.25f});
    }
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
        auto& world=activeMap();
        auto origin=world.plan.origin;
        Scatter rng(i,j,1777);
        for(int n=0;n<640;++n) {
            float x=i*64+64*rng.next(),z=j*64+64*rng.next();
            if(world.sites.bare(x+origin.x,z+origin.z)) continue;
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
                        blade(out.mesh,base-side,base+side,tip,rgb(k%2 ? 0x747739:0x938045),base.y);
                        if(k%4==0) blade(out.mesh,tip-side,tip+side,tip+Vec{.04f,.17f,0},rgb(0xb79968),base.y);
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
                    blade(out.mesh,p,mid-side,tip,rgb(0x434d26),p.y);
                    blade(out.mesh,p,tip,mid+side,rgb(0x59632e),p.y);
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
                float height=(.11f+.22f*rng.next())*std::min(1.6f,h->cover)*h->tuftScale;
                for(int k=0;k<7;++k) {
                    float a=angle+k*2.4f;
                    Vec dir{std::sin(a),0,std::cos(a)},side{.018f*dir.z,0,-.018f*dir.x};
                    auto base=p+dir*.055f;
                    blade(out.mesh,base-side,base+side,base+dir*(height*.54f)+Vec{0,height*(.6f+.4f*rng.next()),0},
                          rgb(k%2 ? 0x86794a : 0x697044),base.y);
                }
            }
        }
    }
    // Only debris and litter use the stone and timber snow response.
    for(auto& v:out.mesh) if(v.material==0) v.material=17;
    return std::move(out.mesh);
}
}
