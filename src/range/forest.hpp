// surface_data.hpp and world.hpp use this file to construct tree geometry at the requested level of detail.
// It uses shapes.hpp to emit consistently wound primitives for meshes and collision.
#pragma once
#include "shapes.hpp"
#include "broadleaf.hpp"
#include <memory>

namespace top::range {
struct Tree {
    Vec root;
    float scale,angle;
    int species;
    int variant{};
};
using Forest=std::shared_ptr<const std::vector<Tree>>;

// Tree vertices reuse the tint channels for UV and local brightness.
struct TreeBuilder {
    Mesh mesh;
    unsigned seed=709;
    float random() { seed=1664525u*seed+1013904223u; return float(seed>>8)/16777216; }
    static Vec radial(float a) { return {std::cos(a),0,std::sin(a)}; }
    void quad(Vec a,Vec b,Vec c,Vec d,float start,float end,float light,float kind,float l=0,float r=1) {
        Vertex v[]={{a,{l,start,light},kind},{b,{r,start,light},kind},
                    {c,{r,end,light},kind},{d,{l,end,light},kind}};
        for(int i:{0,1,2,0,2,3}) mesh.push_back(v[i]);
    }
    void wood(Vec a,Vec b,float root,float tip,int sides,float offset=0) {
        auto axis=infantry::unit(b-a);
        Vec u=infantry::unit(infantry::cross(axis,std::abs(axis.y)>.98f ? Vec{0,0,1}:Vec{0,1,0}));
        auto v=infantry::cross(axis,u);
        auto point=[&](float f){return u*std::cos(f*6.283185f)+v*std::sin(f*6.283185f);};
        for(int j=0;j<sides;++j) {
            float l=float(j)/sides,r=float(j+1)/sides;
            Vec x=point(l),y=point(r);
            quad(a+x*root,a+y*root,b+y*tip,b+x*tip,offset,offset+infantry::length(b-a)*.86f,1,40,l,r);
        }
    }
    // Sample the corresponding height in the four-view crown. The lower
    // trunk remains geometry so the root stays fixed on sloping ground.
    void crown(float low,float high,float material) {
        for(int i=0;i<3;++i) {
            Vec w=radial(i*1.0472f)*4,a{0,low,0},b{0,high,0};
            quad(a-w,a+w,b+w,b-w,(low+.5f)/20.48f,(high+.5f)/20.48f,1,material);
        }
    }
    void spruce(int lod) {
        Vec prev{0,-.32f,0};
        float radius=.34f;
        // Retain the flared foot and bark scale. The small deviations of
        // the upper trunk no longer need a ring every metre.
        for(int j:{0,3,6,9,12,15}) {
            if(lod>=2 && j!=15) continue;
            if(lod==1 && j!=0 && j!=6 && j!=15) continue;
            float r=j==0 ? .235f : .207f*(1-j/15.f)+.012f;
            Vec next{.035f*std::sin(j*.6f),float(j),.047f*std::sin(j*.4f)};
            wood(prev,next,radius,r,lod==0 ? 9 : lod==1 ? 6 : 4,prev.y*.86f);
            prev=next;
            radius=r;
        }
        for(int j=0;j<18;++j) {
            Vec a{0,.6f+j*.145f,0};
            Vec b=a+radial(2.4f*j)*(.18f+.52f*random())+Vec{0,-.19f,0};
            if(!lod) wood(a,b,.043f,.01f,3);
        }
        for(int ring=0;ring<22;++ring) {
            float t=ring/22.f;
            float y=2.88f+11.98f*t;
            int count=7-(ring>16);
            for(int j=0;j<count;++j) {
                float angle=2.4f*ring+(j+random()*.43f)*6.283185f/count;
                float length=(.27f+2.73f*std::pow(1-t,.78f))*(.59f+.58f*random());
                float lean=.56f*t-.51f+random()*.27f;
                float light=.72f+.24f*t+.19f*random();
                Vec start{0,y+.57f*random(),0};
                Vec axis=radial(angle),side=radial(angle+1.5708f);
                auto spine=[&](float u) {
                    return start+(axis*u+Vec{0,u*(lean-.12f+.15f*u),0}+side*(.09f*u*u))*length;
                };
                // Keep a single tapered core where it can actually be seen.
                // Never skip random draws when changing detail. Matching branches
                // must stay anchored at the same height, length and azimuth.
                if(!lod || (lod==1 && ring<9))
                    wood(start,spine(.73f),.015f*length,.004f*length,3);
                for(int sheet=-1;sheet<=1;++sheet) {
                    if(lod==2 && sheet==1) continue;
                    auto edge=[&](float u,float sign) {
                        float width=length*((lod==2 ? .29f : lod==1 ? .236f : .196f)+.071f*std::sin(u*3.14f));
                        Vec sweep=sheet==0 ? side*sign :
                            side*(sheet*(.42f+.63f*sign))+Vec{0,-.74f-.96f*sign,0};
                        float twist=.27f*std::sin(angle*3+u*4+sheet);
                        return spine(.05f+u)+(sweep+Vec{0,sign*twist,0})*width;
                    };
                    // Preserve the droop along the underside of nearby boughs.
                    int cuts=lod ? 1 : (sheet==0 ? 3 : 2);
                    for(int k=0;k<cuts;++k) {
                        float a=float(k)/cuts,b=float(k+1)/cuts;
                        quad(edge(a,-1),edge(a,1),edge(b,1),edge(b,-1),a,b,light,41);
                    }
                }
                // Pendant secondary sprays break the lower silhouette.
                if(t<.68f) for(float s:{-1.f,1.f}) {
                    float u=.48f+.4f*random();
                    Vec a=spine(u),b=a+(axis*.13f+side*(s*.13f)+Vec{0,-.19f-random()*.24f,0})*length;
                    auto width=axis*(length*.115f);
                    if(!lod) quad(a-width,a+width,b+width,b-width,0,1,light,41);
                }
            }
        }
    }
    // Scots pine carries the crown high. The whorls open out into fans.
    void pine(int lod) {
        wood({0,-.38f,0},{0,18,0},.23f,.023f,lod==0 ? 9 : lod==1 ? 6 : 4);
        for(int j=0;j<22;++j) {
            Vec a{0,2+j*.35f,0};
            auto b=a+radial(j*2.4f)*(.37f+.62f*random())+Vec{0,.3f,0};
            if(lod<=1) wood(a,b,.041f,.008f,3);
        }
        for(int i=0;i<54;++i) {
            float t=i/54.f,a=2.4f*i+random()*.48f;
            Vec axis=radial(a),side=radial(a+1.57f);
            Vec root{0,8.2f+t*9,0};
            float r=(2.5f-1.6f*t*t)*(.63f+.51f*random());
            Vec elbow=root+axis*(r*.56f)+Vec{0,.33f+random()*.39f,0};
            if(lod<=1) wood(root,elbow,.062f,.033f,3);
            for(int j=-2;j<=2;++j) {
                Vec end=elbow+axis*(r*.53f)+side*(j*r*.23f)+Vec{0,.45f+random()*.68f,0};
                if(lod==2 && j%2) continue;
                Vec start=lod>=2 ? root : elbow;
                if(!lod && !(j%2)) wood(elbow,(elbow+end)*.5f,.028f,.011f,3);
                Vec width=side*(.52f+.105f*lod);
                int planes=!lod ? 3 : lod==2 ? 1 : 2;
                for(int k=0;k<planes;++k) {
                    Vec w=k==0 ? width : width*.47f+Vec{0,k==1 ? .48f : -.48f,0};
                    if(!lod && k==0) {
                        auto mid=(start+end)*.5f-Vec{0,.14f,0};
                        quad(start-w,start+w,mid+w,mid-w,0,.5f,.95f,42);
                        quad(mid-w,mid+w,end+w,end-w,.5f,1,.95f,42);
                    } else quad(start-w,start+w,end+w,end-w,0,1,.95f,42);
                }
            }
        }
    }
    // The last solid level uses the same cutout as the rotating view.
    // Keep the foot three-dimensional, but stop it inside the crown so
    // a dark pole never runs in front of the textured upper branches.
    void distant(int species,float material) {
        struct Profile { float foot,base,tip,top,low,high; };
        constexpr Profile profiles[]={
            {-.32f,.34f,.19f,1.8f,1.f,15.5f},  // spruce
            {-.38f,.23f,.13f,8.4f,7.6f,19.4f}, // pine
            {-.38f,.19f,.16f,2.2f,1.4f,13.5f}, // birch
            {-.38f,.19f,.16f,2.2f,1.4f,8.5f},  // snag
            {-.38f,.19f,.12f,5.f,2.f,13.5f}    // leafy birch
        };
        bool leafy=species==2 && material>45;
        auto p=profiles[leafy ? 4 : species];
        wood({0,p.foot,0},{0,p.top,0},p.base,p.tip,4);
        if(species==2 && !leafy) for(auto& v:mesh) v.colour.z=2.65f;
        crown(p.low,p.high,material);
    }
    // Leaf sprays sample just the filled crown within an atlas sector. A
    // second, slanted face keeps the crown full from above. The lowest mesh
    // uses the same silhouette as the facing card it will transition to.
    void leafy(int lod,int variant,float material) {
        bare(lod+1,false);
        leafClusters(variant,[&](int i,Vec p,float r){
            Vec axis=radial(i*2.4f),w=radial(i*2.4f+1.571f)*(r*1.11f);
            Vec up{0,r*1.20f,0};
            float shade=.81f+p.y*.026f;
            auto spray=[&](Vec u,Vec v){
                // Negative brightness tags a local spray within the full crown atlas.
                quad(p-u-v,p+u-v,p+u+v,p-u+v,.12f,.664f,-shade,material);
            };
            spray(w,up-axis*(.35f*r));
            if(lod<2 || !(i%2)) spray(w,axis*r+up*.24f);
            if(!lod) spray(axis*r,up);
        });
    }
    void bare(int lod,bool snag) {
        wood({0,-.38f,0},{0,snag ? 8.f : 12.f,0},.19f,snag ? .075f : .017f,lod==0 ? 9 : lod==1 ? 6 : 4);
        if(!snag) for(auto& v:mesh) v.colour.z=2.65f;
        for(int i=0;i<26;++i) {
            float angle=i*2.4f+random()*.46f;
            Vec start{0,1.9f+i*(snag ? .22f : .33f),0};
            Vec dir=radial(angle);
            float reach=snag ? .24f+random()*.9f : (2.4f-.047f*i)*(.56f+random()*.5f);
            Vec elbow=start+dir*reach+Vec{0,reach*.58f,0};
            bool keep=lod<2 || (lod==2 ? (!snag || i%2==0) : (i%3==0));
            if(keep) wood(start,elbow,.043f,.016f,3);
            if(snag) continue;
            for(int j=-1;j<=1;++j) {
                auto d=radial(angle+j*.96f);
                Vec tip=elbow+d*(.43f+random()*.52f)+Vec{0,.8f+random()*.91f,0};
                if(!keep || (lod==3 && j)) continue;
                wood(elbow,tip,.019f,.006f,3);
                if(lod<=1) for(int k=0;k<6;k+=lod ? 3 : 2) {
                    Vec twig=elbow+(tip-elbow)*(.19f+.14f*k);
                    wood(twig,twig+radial(angle+k*1.73f)*.44f+Vec{0,.44f,0},.009f,.002f,3);
                }
            }
        }
    }
};
// Five spruce, five pine, three birch and one snag. Distant crowns
// share a four-view atlas per species.
inline constexpr int variants=14,cardLevel=4,cardStart=variants*cardLevel,treeGroups=cardStart+4;
inline constexpr int groupSpecies(int i) {
    if(i>=cardStart) return i-cardStart;
    int variant=i%variants;
    return variant==13 ? 3 : variant/5;
}
inline Mesh treeModel(int species,int lod,int variant=0,Broadleaf phase=Broadleaf::bare) {
    TreeBuilder b;
    b.seed+=variant*691;
    // Fractional material selects the seasonal tint without changing the
    // tree texture index or the shared instance layout.
    float material=43.f+species+(species==2 ? .25f*int(phase) : 0.f);
    if(lod==cardLevel) {
        b.quad({-4,-.5f,0},{4,-.5f,0},{4,19.98f,0},{-4,19.98f,0},0,1,1,material);
    } else if(lod==3) b.distant(species,material);
    else if(species==0) b.spruce(lod);
    else if(species==1) b.pine(lod);
    else if(species==2 && phase!=Broadleaf::bare) b.leafy(lod,variant,material);
    else b.bare(lod,species==3);
    return std::move(b.mesh);
}
}
