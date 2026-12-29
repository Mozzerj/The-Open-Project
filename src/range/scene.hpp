// The session loader and benchmarks build terrain, collision and initial objects here.
// World stores simulation geometry. Koivu and the range builders supply layout-specific data.
#pragma once
#include "score.hpp"
#include "meridia.hpp"
#include "world.hpp"
#include "shapes.hpp"
#include <array>
#include <cstdint>

namespace top::range {
inline float height_node(int ix, int iz) {
    float x = float(ix), z = float(iz);
    float d = std::sqrt(length2(x,z));
    float fade = saturate((d-44)/35);
    // Level service road through the floor of the valley.
    float verge = saturate((std::abs(x)-4)/16);
    return fade*verge*(5 + 3*std::sin(.075f*x+.08f*z) + 2*std::sin(.11f*z-.06f*x)
                 + .7f*std::sin(.25f*x)*std::cos(.23f*z)+.14f*std::sin(x*.91f+z*.38f));
}

inline float levelNode(int x,int z) {
    // Isolated practice bank west of the level fixtures.
    if(x<=-32 || x>=-20 || z<=4 || z>=20) return 0;
    float height=z<=6 ? 3.2f : std::min(3.2f,(20-z)*.32f);
    return height*std::min(1.f,std::min(x+32,-20-x)*.5f);
}
inline float flatNode(int,int) {return 0;}
inline float bankNode(int x,int z) {return assets().floor.elevation(x,z);}
inline const Terrain flatTerrain{flatNode,114.f};
inline const Terrain gridTerrain{levelNode,114.f};
inline const Terrain ridgeTerrain{height_node,114.f};

struct SceneOutput : MeshOutput {
    Sight collision;
    bool visuals=true;
    void tri(Vec a,Vec b,Vec c,Vec colour,float m=0,Surface surface=Surface::ordinary) {
        collision.triangle(a,b,c,surface);
        if(visuals) MeshOutput::tri(a,b,c,colour,m);
    }
};
struct Scene : Shapes<SceneOutput> {
    World world{ridgeTerrain};
    std::uint32_t seed=assets().seed;
    float random() { seed=seed*1664525u+1013904223u; return float(seed>>8)/16777216; }
    void box(float x,float y,float z,float w,float h,float d,unsigned colour,
             bool solid=false,float m=2,Surface surface=Surface::ordinary) {
        if(solid) {
            Vec a{x-w/2,y,z-d/2};
            world.solids.push_back({a,{x+w/2,a.y+h,z+d/2}});
        }
        Shapes<SceneOutput>::box(x,y,z,w,h,d,colour,m,surface);
    }
    void container(float x,float y,float z,unsigned paint) {
        box(x,y,z,2.5f,2.6f,6.1f,paint,true);
        for (int side:{-1,1}) {
            for (int i=-13;i<=13;++i)
                box(x+side*1.25f,y+.12f,z+i*.21f,.065f,2.36f,.12f,paint);
            for (float h:{0.f,2.48f})
                box(x+side*1.25f,y+h,z,.10f,.12f,6.2f,0x343d39);
            float face=z+side*3.06f;
            for (int k=-1;k<=1;++k)
                box(x+k*1.19f,y,face,.055f,2.61f,.08f,0x303734);
            for (float off:{-.94f,-.31f,.31f,.94f}) {
                box(x+off,y+.08f,face,.044f,2.44f,.09f,0xb1b4a4);
                box(x+off,y+.91f,face,.22f,.055f,.13f,0x40443f);
            }
            box(x+.62f,y+1.79f,face,.42f,.25f,.055f,0xe9dec1);
            for (int i=0;i<3;++i)
                box(x+.61f,y+1.83f+i*.066f,face,.32f,.018f,.065f,0x393934);
            box(x-.54f,y+1.24f,face,.29f,.25f,.055f,0xe1a132);
        }
    }
    void tower(float x,float z) {
        constexpr unsigned steel=0x494e45;
        for (int a:{-1,1}) for (int b:{-1,1}) {
            float px=x+a*1.65f,pz=z+b*1.65f;
            box(px,0,pz,.35f,6,.35f,steel,true);
            box(px,0,pz,.65f,.7f,.65f,0x99978b,true);
            beam({px,.6f,pz},{x-a*1.65f,5.7f,pz},.08f,steel);
            beam({px,.6f,pz},{px,5.7f,z-b*1.65f},.08f,steel);
        }
        // Concrete plinth closes off the braced footprint.
        box(x,0,z,3.65f,1.15f,3.65f,0xaaa795,true);
        box(x,5.8f,z,5.4f,.32f,5.4f,steel);
        box(x,6.12f,z,4,1.15f,4,0xb4ac88);
        box(x,7.27f,z,4,1.18f,4,0x385460,false,4);
        box(x,8.45f,z,4.9f,.24f,4.9f,steel);
        for (int a:{-1,1}) {
            for (int i=-2;i<=2;++i) {
                box(x+i,7.22f,z+a*2,.075f,1.25f,.09f,steel);
                box(x+a*2,7.22f,z+i,.09f,1.25f,.075f,steel);
                box(x+i*1.28f,6,z+a*2.58f,.055f,1,.055f,steel);
                box(x+a*2.58f,6,z+i*1.28f,.055f,1,.055f,steel);
            }
            box(x,7,z+a*2.58f,5.2f,.055f,.055f,steel);
            box(x+a*2.58f,7,z,.055f,.055f,5.2f,steel);
        }
        box(x-1,8.6f,z,.09f,4.5f,.09f,steel);
        for (int i=0;i<4;++i) box(x-1,10+i*.7f,z,1.55f-i*.27f,.055f,.055f,steel);
        box(x-1,13,z,.15f,.19f,.15f,0xf34127);
    }
    void shed(float x,float z) {
        constexpr unsigned siding=0x78847c, steel=0x394345, safety=0xe3a235;
        // Raised shutters at the front and a solid rear wall.
        box(x,0,z-5.9f,13,5,.2f,siding,true);
        for(int side:{-1,1}) {
            float end=z+side*6;
            float edge=x+side*6.4f;
            tri({x-6.5f,5,end},{x,7,end},{x+6.5f,5,end},rgb(0x69756a));
            quad({x,7.1f,z-6.4f},{x,7.1f,z+6.4f},{x+side*6.9f,5,z+6.4f},
                 {x+side*6.9f,5,z-6.4f},rgb(steel),2);
            box(edge,0,z,.2f,5,11.6f,siding,true);
            box(x+side*5.125f,0,z+5.9f,2.75f,5,.2f,siding,true);
            box(x+side*3.85f,0,z+6,.2f,4.4f,.15f,steel);
            box(x+side*3.85f,.1f,z+6,.21f,1.05f,.16f,safety,false,3);
            for(int i=-5;i<=5;++i)
                box(x+side*6.51f,3,z+i,.11f,1.13f,.91f,0x425766,false,4);
            for(int i=-4;i<=4;i+=4) {
                box(x+side*6.18f,0,z+i,.22f,5,.16f,steel,true);
                box(x+side*3.1f,4.85f,z+i,6.2f,.16f,.14f,steel);
                box(x+side*3.1f,4.79f,z+i,2,.055f,.2f,0xffedc6,false,7);
            }
        }
        box(x,4.3f,z+5.9f,7.5f,.7f,.2f,0x49514d,true);
        for(int i=0;i<4;++i) box(x,4.32f+i*.17f,z+6,7.5f,.03f,.06f,steel);
        // Rear mezzanine. Leave the right-hand stair entrance open.
        box(x,2.5f,z-4,12.6f,.2f,3.6f,steel,true);
        for(float off:{-5.8f,0.f,5.8f}) box(x+off,0,z-2.45f,.2f,2.5f,.2f,steel,true);
        auto guard=[&](float l,float r) {
            float mid=x+(l+r)*.5f;
            for(float h:{3.2f,3.7f}) box(mid,h,z-2.25f,r-l,.06f,.07f,safety);
            for(float i=l;i<=r;i+=1.3f) box(x+i,2.7f,z-2.25f,.06f,1,.06f,safety);
            box(x+r,2.7f,z-2.25f,.06f,1,.06f,safety);
            world.solids.push_back({{x+l,2.7f,z-2.3f},{x+r,3.76f,z-2.2f}});
        };
        guard(-6.2f,1.5f);
        guard(3.5f,6.2f);
        for(int i=0;i<15;++i) {
            float h=(i+1)*.18f, centre=z+3.02f-i*.36f;
            box(x+2.5f,0,centre,2,h,.36f,0x626c67,true);
            box(x+2.5f,h-.035f,centre+.165f,2,.04f,.044f,safety);
            for(float side:{1.5f,3.5f}) {
                box(x+side,h,centre,.065f,1,.065f,safety);

                world.solids.push_back({{x+side-.04f,0,centre-.18f},
                                        {x+side+.04f,h+1.01f,centre+.18f}});
            }
        }
        for(float side:{1.5f,3.5f}) {
            Vec a{x+side,1.09f,z+3.2f}, b{x+side,3.79f,z-2.2f};
            Vec u{.037f,0,0},v{0,.037f,0},paint=rgb(safety);
            quad(a-u+v,b-u+v,b+u+v,a+u+v,paint);
            quad(a-u-v,b-u-v,b+u-v,a+u-v,paint);
            for(float sign:{-1.f,1.f}) {
                Vec l=a+u*sign,r=b+u*sign;
                quad(l-v,r-v,r+v,l+v,paint);
            }
        }
        // Stacked stores leave a clear lane along the left of the stairs.
        for(int i=0;i<3;++i) {
            float cx=x-4.6f, cz=z+2.7f-i*2.1f;
            box(cx,0,cz,2.2f,1.15f,1.6f,0x91805b,true);
            for(float d:{-.75f,.75f}) box(cx+d,0,cz,.08f,1.17f,1.63f,steel);
            if(i==1) box(cx,1.15f,cz,1.9f,.91f,1.45f,0x77734d,true);
        }
    }
    void power_line() {
        constexpr unsigned pole=0x584633, cable=0x353938;
        for (int i=0;i<=6;++i) {
            float z=28.f-11*i;
            box(-4.04f,0,z,.17f,6.7f,.17f,pole,true);
            box(-4.04f,6.17f,z,1.72f,.12f,.11f,pole);
            box(-4.04f,.7f,z,.18f,.33f,.18f,0xe0c28a);
            for (float x:{-4.74f,-4.04f,-3.34f}) {
                box(x,6.28f,z,.09f,.19f,.09f,0x495453);
                if (i==6) continue;
                auto point=[&](float t) {return Vec{x,6.47f-1.4f*t*(1-t),z-11*t};};
                for (int j=0;j<8;++j)
                    beam(point(j/8.f),point((j+1)/8.f),.016f,cable);
            }
        }
    }
    void pine(float x,float z,float h) {
        float y=world.terrain.ground(x,z);
        box(x,y-.45f,z,.30f,h*.76f,.30f,0x4b3930,true);
        float hue=.7f+random()*.45f;
        for (int ring=0;ring<5;++ring) {
            float bottom=y+h*(.15f+.15f*ring), r=h*(.195f-.025f*ring);
            Vec peak{x,bottom+h*(.43f-.04f*ring),z};
            for (int i=0;i<10;++i) {
                float a=i*.628319f+ring*1.2f;
                float span=r*(.76f+.42f*random());
                auto branch=[&](float angle) {
                    return Vec{x+span*std::cos(angle),bottom-random()*.55f,z+span*std::sin(angle)};
                };
                tri(peak,branch(a),branch(a+.84f),rgb(0x35503c)*(hue+ring*.055f),5);
            }
        }
    }
    struct Empty {};
    explicit Scene(Empty) {}
    enum class Layout { depot,range,grid,finland,island,flat,track };
    // A clear firing line. Only the striped plate has the effects material.
    void rangeBay() {
        // A physical supply case just left of the firing line.
        auto casePart=[&](float x,float y,float z,float w,float h,float d,unsigned paint,bool solid=false) {
            box(x,y,z,w,h,d,paint,solid,2,Surface::crate);
        };
        world.supplyAnchor=Vec{-1.35f,.74f,17.05f};
        if(world.injuryDrill) {
            PhysicalObject supply{{-1.35f,.36f,17.05f},{.525f,.36f,.34f}};
            supply.flags=movable|droppable|storage|pushable|pullable|portable|twoHands;
            supply.kg=9;
            supply.host=Store::supply;
            supply.sleeping=true;
            world.initial.push_back(supply);
        } else fixedCase(casePart);
        place(assets().packaged ? assets().targets : diagnosticStructure("targets"));
    }
    void place(const Structure& rows) {
        for(auto b:rows) {
            if(b.anchored){
                if(!world.terrain.contains(b.originX,b.originZ,.01f))throw std::runtime_error("Structure origin outside terrain");
                b.x+=b.originX;b.z+=b.originZ;
                b.y+=world.terrain.ground(b.originX,b.originZ);
            }
            bool draw=visuals;
            if(b.collisionOnly) visuals=false;
            if(b.container) container(b.x,b.y,b.z,b.colour);
            else box(b.x,b.y,b.z,b.w,b.h,b.d,b.colour,b.solid,float(b.material),Surface(b.surface));
            visuals=draw;
        }
    }
    template<class Part>
    static void fixedCase(Part casePart) {
        casePart(-1.35f,0,17.05f,1.05f,.72f,.68f,0x555d3d,true);
        constexpr unsigned seal=0x272a24,rim=0x65694d,hardware=0x88897b;
        casePart(-1.35f,.619f,17.05f,1.059f,.024f,.69f,seal);
        casePart(-1.35f,.643f,17.05f,1.065f,.078f,.695f,rim);
        casePart(-1.35f,.025f,17.05f,1.06f,.055f,.694f,0x414731);
        for(int i=-2;i<=2;++i) casePart(-1.35f+.112f*i,.72f,17.05f,.052f,.012f,.56f,0x74775c);
        for(float x:{-1.7f,-1.f}) {
            casePart(x,.02f,17.05f,.065f,.715f,.71f,0x30352a);
            casePart(x,.49f,17.411f,.091f,.185f,.021f,seal);
            casePart(x,.506f,17.425f,.067f,.136f,.013f,hardware);
            casePart(x,.531f,17.435f,.046f,.072f,.014f,0x43463c);
            casePart(x,.612f,17.44f,.08f,.013f,.012f,hardware);
        }
        for(float x:{-1.88f,-.82f}) {
            casePart(x,.322f,17.05f,.022f,.16f,.31f,seal);
            for(float z:{16.92f,17.18f}) casePart(x,.371f,z,.063f,.064f,.036f,hardware);
            casePart(x,.355f,17.05f,.071f,.047f,.266f,0x393c31);
        }
        casePart(-1.35f,.38f,17.397f,.31f,.13f,.02f,0xc9a862);
        for(int i=0;i<3;++i) casePart(-1.37f,.403f+i*.031f,17.408f,.22f-i*.043f,.012f,.003f,seal);
    }
    void placeObjects() {
        int base=int(world.initial.size());
        for(auto o:assets().objects) {
            if(o.support>=0) o.support+=base;
            if(o.has(hinged)) {
                auto x=o.pivot.x+o.half.x,z=o.pivot.z;
                for(float side:{-1.f,1.f}) box(x+side*(o.half.x+.43f),0,z,.76f,2*o.pivot.y,.21f,0x5a6469,true);
                box(x,2*o.pivot.y,z,2*o.half.x+1.62f,.21f,.21f,0x414c53,true);
            }
            world.initial.push_back(o);
        }
    }
    void handlingBay() {
        if(!assets().objects.empty()) {
            placeObjects();
            box(22,0,17,1.7f,.72f,.84f,0x505d63,true);
            return;
        }
        for(float x:{15.25f,18.25f,21.25f}) {
            for(float side:{-1.f,1.f}) box(x+side*.97f,0,14,.76f,2.22f,.21f,0x5a6469,true);
            box(x,2.22f,14,2.70f,.21f,.21f,0x414c53,true);
            PhysicalObject panel{{x,1.11f,14},{.54f,1.09f,.024f}};
            panel.pivot=panel.center-Vec{panel.half.x,0,0};
            panel.flags=hinged;
            panel.kg=27;
            panel.high=1.5707963f;
            panel.locked=x==21.25f;
            panel.latched=x!=18.25f;
            if(!panel.latched) panel.rotate(.37f);
            world.initial.push_back(panel);
        }
        auto cargo=[&](Vec center,Vec half,float kg,unsigned flags) {
            PhysicalObject box{center,half};
            box.flags=movable|pushable|pullable|flags;
            box.kg=kg;
            box.sleeping=true;
            world.initial.push_back(box);
        };
        constexpr unsigned lift=portable|graspable|droppable;
        cargo({17,.22f,17},{.34f,.22f,.26f},13,lift|twoHands);
        cargo({17,.55f,17},{.18f,.11f,.105f},2,lift|throwable);
        world.initial.back().support=int(world.initial.size())-2;
        cargo({18.4f,.11f,17},{.18f,.11f,.105f},2,lift|throwable);
        cargo({20,.35f,17},{.49f,.35f,.35f},42,twoHands);
        cargo({15,.22f,17},{.34f,.22f,.26f},13,lift|twoHands);
        box(22,0,17,1.7f,.72f,.84f,0x505d63,true);
    }
    void flatFloor() {
        const auto& f=assets().floor;
        // Material 19 carries the two world-space grid frequencies in its unused tint.
        Vec tint=f.minor>0 ? Vec{-1/f.minor,1/f.major,0} : rgb(0x83888a);
        auto patch=[&](float x,float z,float u,float v) {
            auto point=[&](float a,float b){return Vec{a,f.elevation(int(a),int(b)),b};};
            auto a=point(x,z),b=point(x,v),c=point(u,v),d=point(u,z);
            quad(a,b,c,d,tint,f.minor>0 ? 19 : 16);
            world.roadMesh.push_back({a,b,c});
            world.roadMesh.push_back({a,c,d});
        };
        float e=f.extent;
        if(!f.height) { patch(-e,-e,e,e); return; }
        // Only the sloped patch needs terrain cells. Keep surrounding slabs intact.
        int l=f.x-f.width/2,r=f.x+f.width/2,n=f.z-f.top/2-f.run,s=f.z+f.top/2+f.run;
        patch(-e,-e,l,e); patch(r,-e,e,e);
        patch(l,-e,r,n); patch(l,s,r,e);
        for(int z=n;z<s;z+=2) for(int x=l;x<r;x+=2) patch(x,z,x+2,z+2);
    }
    void gridBay() {
        world.vehicles=world.externalCamera=true;
        if(assets().walkable==1) world.initialVehicle=Truck(VehicleType::walk,{1,1.033f,23});
        world.injuryDrill=true;
        world.casualty=true;
        // Replace one patch of the grid with the same bank used for support.
        auto floor=[&](float x,float z,float u,float v) {
            // Flat collision stays two triangles. Split only the visual mesh
            // and cut the painted lines into it, without coplanar overlays.
            world.roadMesh.push_back({Vec{x,0,z},Vec{u,0,v},Vec{u,0,z}});
            world.roadMesh.push_back({Vec{x,0,z},Vec{x,0,v},Vec{u,0,v}});
            collision.triangle({x,0,z},{u,0,z},{u,0,v});
            collision.triangle({x,0,z},{u,0,v},{x,0,v});
            if(!visuals) return;
            auto cuts=[](float a,float b,std::initializer_list<float> edges) {
                std::vector<float> values{a,b};
                for(float t=a+16;t<b;t+=16) values.push_back(t);
                for(float t:edges) if(t>a && t<b) values.push_back(t);
                for(float edge:{-115.f,115.f}) if(edge>a && edge<b) values.push_back(edge);
                std::sort(values.begin(),values.end());
                values.erase(std::unique(values.begin(),values.end()),values.end());
                return values;
            };
            auto xs=cuts(x,u,{-2.35f,-2.25f,2.25f,2.35f});
            auto zs=cuts(z,v,{-32,15.95f,16.05f});
            for(std::size_t i=1;i<xs.size();++i) for(std::size_t j=1;j<zs.size();++j) {
                Vec a{xs[i-1],0,zs[j-1]},b{xs[i],0,zs[j]};
                Vec mid=(a+b)*.5f;
                bool paint=std::abs(mid.x)<2.35f && mid.z>-32 && mid.z<16.05f &&
                           (std::abs(mid.x)>2.25f || mid.z>15.95f);
                bool survey=std::max(std::abs(mid.x),std::abs(mid.z))<115;
                int material=paint ? 18 : survey ? 19 : 16;
                auto colour=rgb(0x697681);
                MeshOutput::tri(a,{b.x,0,a.z},b,colour,float(material));
                MeshOutput::tri(a,b,{a.x,0,b.z},colour,float(material));
            }
        };
        floor(-400,-400,400,4);
        using S=SurfaceType;
        world.soilArea={-4,44,3,5,{
            S::wet,S::grass,S::gravel,
            S::mud,S::sand,S::dirt,
            S::mud,S::deep,S::rock,
            S::ice,S::snow,S::wet,
            S::asphalt,S::dirt,S::concrete}};
        floor(-400,20,400,44);
        floor(-400,44,-4,84);
        floor(20,44,400,84);
        floor(-400,84,400,400);
        floor(-400,4,-32,20);
        floor(-20,4,400,20);
        auto node=[this](int x,int z) { return Vec{float(x),world.terrain.node(x,z),float(z)}; };
        for(int z=4;z<20;z+=2) for(int x=-32;x<-20;x+=2) {
            Vec a=node(x,z),b=node(x+2,z),c=node(x+2,z+2),d=node(x,z+2);
            quad(a,b,c,d,rgb(0x697681),16);
            world.roadMesh.push_back({a,c,b});
            world.roadMesh.push_back({a,d,c});
        }
        rangeBay();
        handlingBay();
        place(assets().packaged ? assets().obstacles : diagnosticStructure("obstacles"));
    }
    void winterForest(bool expanded) {
        auto& area=world.soilArea;
        int length=expanded ? 480 : 176;
        int radius=expanded ? koivu::radius : 252;
        auto track=expanded ? koivu::road : finland::track;
        auto verge=expanded ? koivu::verge : finland::verge;
        bool detailed=!expanded || assets().forestry;
        if(detailed) area={-16,-length,4,length/4,std::vector<SurfaceType>(length,SurfaceType::snow)};
        if(expanded && island::activeMap().plan.ground.side) area.map=&island::activeMap().plan.ground;
        area.relief=expanded;
        area.height=expanded ? koivu::bed : finland::section;
        area.classify=expanded ? koivu::material : finland::material;
        Soil ground;
        ground.area=area;
        if(detailed) world.initialVehicle=Truck(assets().walkable==0?VehicleType::direct:VehicleType::walk,{0,ground.ground(0,-166)+(assets().walkable==0?.89f:1.033f),-166});
        if(detailed) world.start={3.4f,ground.ground(3.4f,-173),-173};
        world.heading=-2.72f;
        auto road=std::make_shared<std::vector<std::array<Vec,3>>>();
        auto point=[&](int x,int z){ return Vec{float(x),world.terrain.node(x,z),float(z)}; };
        mesh.reserve(visuals ? 6*radius*radius : 0);
        road->reserve(2*radius*radius);
        for(int z=-radius;z<radius;z+=2) for(int x=-radius;x<radius;x+=2) {
            if(detailed && x>=-16 && x<16 && z>=-length && z<length) continue;
            auto a=point(x,z),b=point(x+2,z),c=point(x+2,z+2),d=point(x,z+2);
            if(auto column=area.column(x+1.f,z+1.f))
                quad(a,b,c,d,{column->brightness(),1,1},float(column->finish()));
            else quad(a,b,c,d,rgb(0xe1e7eb),expanded ? 38 : 34);
            road->push_back({a,c,b});
            road->push_back({a,d,c});
        }
        if(expanded && !assets().forestry) {
            world.landscape=road;
            return;
        }
        if(expanded && visuals) for(int z=-radius;z<radius;z+=2) {
            float a=koivu::channel(float(z)),b=koivu::channel(float(z+2));
            Vec p{a,-.92f,float(z)},q{b,-.92f,float(z+2)},side{assets().streamWidth*.5f,0,0};
            MeshOutput::tri(p-side,p+side,q+side,rgb(0x446470),39);
            MeshOutput::tri(p-side,q+side,q-side,rgb(0x446470),39);
        }
        world.landscape=road;
        auto trees=std::make_shared<std::vector<Tree>>();
        auto surface=[&](float x,float z) {
            return area.contains(x,z) ? ground.ground(x,z) : world.terrain.ground(x,z);
        };
        auto plant=[&](float x,float z) {
            if(assets().density==0) return;
            if(expanded && (koivu::bank(x,z)<7 || verge(x,z)<5.9f || surface(x,z)<-.4f)) return;
            if(area.contains(x,z) && verge(x,z)<(z<-158 ? 8.f : 5.6f)) return;
            float y=surface(x,z),scale=(assets().minScale+(assets().maxScale-assets().minScale)*random())*assets().scale,chance=random();
            int species=0;
            while(species<3 && chance>=assets().threshold[species]) ++species;
            // Preserve the authored stand positions and RNG stream across detail changes.
            unsigned placement=seed>>8;
            int variant=int(placement%unsigned(species==2 ? 3 : species==3 ? 1 : 5));
            if(species<2 && placement%assets().youngEvery==0) scale*=assets().youngScale;
            trees->push_back({{x,y,z},scale,random()*6.283f,species,variant});
            float r=assets().radius[species]*scale,h=assets().heights[species]*scale;
            bool draw=visuals;
            visuals=false;
            box(x,y-.35f,z,2*r,h+.35f,2*r,0,true,2,Surface::timber);
            visuals=draw;
        };
        for(int z=4-radius;z<radius-4;z+=8) for(int x=4-radius;x<radius-4;x+=8)
            if(random()>(expanded ? (1-assets().density)+.22f*std::sin(.05f*x+.016f*z) : .84f-assets().density)) plant(x+random()*6,z+random()*6);
        for(int z=2-length;z<length-1;z+=3) for(float side:{-1.f,1.f}) {
            float at=z+random()*2;
            float x=track(at)+side*(6.2f+random()*6);
            plant(x,at);
            float edge=track(at)+side*(3.7f+random()*1.6f);
            float y=surface(edge,at);
            if(random()<.34f) {
                float r=.17f+random()*.48f;
                Vec centre{edge,y,at};
                world.solids.push_back({centre-Vec{r*.67f,.21f,r*.67f},centre+Vec{r*.67f,r*.63f,r*.67f}});
                auto corner=[&](int i) {return centre+Vec{r*std::cos(i*.8976f),-.16f,r*.8f*std::sin(i*.8976f)};};
                for(int i=0;i<7;++i) {
                    Vec a=corner(i),b=corner(i+1),c=centre+Vec{-.11f,r*.68f,0};
                    tri(a,b,c,rgb(0x51565b));
                    tri(c,c+(a-c)*.57f+Vec{0,.018f,0},c+(b-c)*.57f+Vec{0,.018f,0},rgb(0xd6dee1));
                }
            } else if(visuals && expanded) {
                auto onBank=[&](float t) {
                    float u=edge+.43f*side*t,v=at+.85f*t;
                    return Vec{u,surface(u,v)+.012f,v};
                };
                for(int j=0;j<4;++j) beam(onBank(j*.25f),onBank((j+1)*.25f),.019f,0x564a3d);
            } else if(visuals) {
                Vec a{edge,y+.055f,at},b{edge+.43f*side,y+.09f,at+.85f};
                beam(a,b,.055f,0x514539);
                beam((a+b)*.5f,b+Vec{-.48f,.055f,0},.025f,0x443834);
            }
        }
        if(expanded) {
            // Weathered stream boulders. Use a buried base and a smaller,
            // tilted top so the exposed faces meet the surveyed banks.
            for(int i=0;i<520;++i) {
                float z=random()*1000-500,side=random()<.5f ? -1.f : 1.f;
                float x=koivu::channel(z)+side*(3.4f+random()*8);
                float y=surface(x,z),r=.25f+.96f*random();
                if(y<-.92f-r*.48f || y>1.8f) continue;
                Vec p{x,y,z};
                world.solids.push_back({p-Vec{.7f*r,r,.6f*r},p+Vec{.7f*r,.58f*r,.6f*r}});
                Vec cap=p+Vec{.13f*r,.68f*r,0};
                auto edgePoint=[&](int j) {
                    float a=j*.7853982f;
                    return p+Vec{r*std::cos(a),-.55f*r,.8f*r*std::sin(a)};
                };
                auto shoulder=[&](Vec v) {
                    Vec u=cap+(v-cap)*.72f;
                    u.y=y+.37f*r+.14f*(v.x-x);
                    return u;
                };
                for(int j=0;j<8;++j) {
                    Vec a=edgePoint(j),b=edgePoint((j+1)%8);
                    quad(a,b,shoulder(b),shoulder(a),rgb(0x534f49));
                    tri(shoulder(a),shoulder(b),cap,rgb(y>-.8f ? 0xcdd5dd : 0x65635e));
                }
            }
        }
        // Stem clumps are cosmetic. Use a separate stream so they cannot
        // change tree placement, player contacts or simulation random state.
        if(expanded && visuals) {
            unsigned state=679;
            auto unit=[&](){state=state*1664525u+1013904223u;return float(state>>8)/16777216;};
            for(int i=0;i<2600;++i) {
                float z=unit()*954-477,sign=unit()<.5f ? -1.f : 1.f;
                float x=i%3 ? track(z)+sign*(3.3f+unit()*2.4f) :
                              koivu::channel(z)+sign*(5.f+unit()*6.f);
                float y=surface(x,z);
                if(y<-.91f) continue;
                for(int j=0;j<7;++j) {
                    Vec p{x+.13f*(unit()-.5f),y-.035f,z+.13f*(unit()-.5f)};
                    float h=.09f+unit()*.23f;
                    Vec side{.012f*(unit()-.5f),0,.014f};
                    MeshOutput::tri(p-side,p+side,p+Vec{(unit()-.5f)*.21f,h,(unit()-.5f)*.2f},
                                    rgb(j%2 ? 0x8c7850 : 0xb3a078));
                }
            }
        }
        // Fallen timber stays off the wheel path. Short trunk sections
        // follow the bank and share their bounds with the contact solver.
        for(int i=0;i<14;++i) {
            float z=-160.f+24*i,x=track(z)+(i%2 ? 1 : -1)*8.f;
            for(int j=0;j<4;++j) {
                float t=z+j;
                float y=surface(x,t);
                box(x,y-.04f,t,.31f,.27f,1.03f,0x4b4036,true,2,Surface::timber);
                box(x,y+.23f,t,.23f,.035f,1,0xc6d4dc);
                if(visuals) beam({x,y+.2f,t},{x+.43f,y+.39f,t+.21f},.053f,0x52463b);
            }
        }
        world.forest=trees;
    }
    static Terrain terrainFor(Layout layout) {
        switch(layout) {
            case Layout::flat: return {assets().floor.height ? bankNode : flatNode,assets().floor.extent};
            case Layout::track: return flatTerrain;
            case Layout::island: return island::surface();
            case Layout::finland: return {finland::node,250};
            case Layout::grid: return gridTerrain;
            default: return ridgeTerrain;
        }
    }
    explicit Scene(Layout layout=Layout::depot,bool draw=true,std::stop_token stop={})
        : world(terrainFor(layout)) {
        if(layout==Layout::track) {
            if(!assets().track) throw std::runtime_error("Missing track world profile");
            auto track=*assets().track;
            auto trees=std::make_shared<std::vector<Tree>>();
            world.terrain.track=assets().track.get();
            world.terrain.limit=float(track.distance);
            track.build(mesh,*trees,stop,&world.roadMesh);
            if(stop.stop_requested()) return;
            world.forest=trees;
            for(auto& t:world.roadMesh) collision.triangle(t[0],t[1],t[2]);
            if(!draw) Mesh{}.swap(mesh);
        } else populate(layout,draw);
        collision.seal();
    }
    void populate(Layout layout,bool draw) {
        visuals=draw;
        if(world.terrain.streamed) visuals=false; // Landscape batches the same boxes for rendering.
        for(auto& b:assets().blocks) box(b.x,b.y-b.h/2,b.z,b.w,b.h,b.d,b.colour,true);
        visuals=draw;
        if(layout!=Layout::grid) placeObjects();
        if(layout!=Layout::grid && layout!=Layout::range) { place(assets().targets); place(assets().obstacles); }
        if(layout==Layout::flat) {
            flatFloor();
            world.rangeActors=false;
            world.vehicles=world.externalCamera=assets().walkable>=0;
            if(assets().walkable==1) world.initialVehicle=Truck(VehicleType::walk,{1,1.033f,23});
            return;
        }
        if(layout==Layout::finland || layout==Layout::island) {
            world.vehicles=world.externalCamera=true;
            world.daylight={16.5f,2.f/900,2.53f};
            world.rangeActors=false;
            if(world.terrain.streamed) collision.outerGround=island::ray;
            // Survey maps have no pinned scene mesh. Renderers stream the
            // vegetation prototypes and Jolt requests ground at active bodies.
            if(world.terrain.streamed && (assets().regional || world.terrain.surveyBed->pagedBed)) {
                world.soilArea.map=&island::activeMap().plan.ground;
                world.forest=std::make_shared<std::vector<Tree>>();
                return;
            }
            winterForest(layout==Layout::island);
            return;
        }
        if(layout==Layout::grid) { gridBay(); return; }
        if(visuals) mesh.reserve(550000);
        collision.reserve(350000);
        for (int z=-144;z<144;z+=2) for (int x=-144;x<144;x+=2) {
            auto node=[this](int i,int j){return Vec{float(i),world.terrain.node(i,j),float(j)};};
            quad(node(x,z),node(x+2,z),node(x+2,z+2),node(x,z+2),rgb(0xffffff),1);
        }
        // Distant ridges outside the traversable area.
        auto ridge=[](int i,int j) {
            float a=i*.015625f, d=127.f+j*9;
            float h=std::max(0.f,std::sin((j-2)*.115f))*(47+16*std::sin(9*a+.085f*j)
                   +11*std::cos(18*a)+6*std::sin(39*a+j*.25f)+4*std::sin(81*a+j*.67f)+3*std::cos(51*a-j*.9f));
            return Vec{d*std::sin(a),h-6,d*std::cos(a)};
        };
        for (int i=0;i<403;++i) for (int j=0;j<31;++j)
            quad(ridge(i,j),ridge(i+1,j),ridge(i+1,j+1),ridge(i,j+1),rgb(0x757d79),6);
        if(layout==Layout::range) rangeBay();
        else depot();
        for (int i=0;i<630;++i) {
            float x=random()*246-123,z=random()*246-123;
            if (length2(x,z)<37*37 || std::abs(x)<5) continue;
            pine(x,z,5+random()*9);
        }
    }
    void depot() {
        container(-5.7f,0,7,0xb14a2b);
        container(-8.5f,0,7,0x536753);
        container(-8.5f,2.6f,7,0x3f6270);
        container(6.7f,0,11,0x466462);
        container(9.4f,0,11,0xa18a52);
        container(8,0,-20,0xba5734);
        container(10.7f,0,-20,0x4e6768);
        // Raised loading bench west of the red container. A 75 cm gap
        // allows a prone player to cross underneath in either direction.
        for (float x:{-13.35f,-10.65f}) {
            box(x,0,7,.18f,.75f,3.6f,0x48534d,true);
            box(x,.02f,7,.32f,.08f,3.65f,0x333833,true);
        }
        box(-12,.75f,7,3,.23f,3.6f,0x56636a,true);
        for (float z:{5.2f,8.8f}) box(-12,.79f,z,2.96f,.15f,.025f,0xe1a42a,false,3);
        for (float z:{6.15f,7.85f}) {
            box(-12,.98f,z,2.5f,1.05f,1.55f,0x887552,true);
            for (float x:{-12.9f,-11.1f}) box(x,.98f,z,.08f,1.07f,1.58f,0x41473d);
        }
        power_line();
        tower(7,-5);
        shed(-14,-12);
        shed(19,-9);
        for (int side:{-1,1}) {
            for (float z:{4.f,-10.f,-25.f}) {
                float x=side*3.1f;
                box(x,0,z,2.5f,.91f,.65f,0xb8b6a7,true);
                box(x,.45f,z,2.38f,.28f,.68f,0xf8b52f,false,3);
                if (z<0) {
                    // Painted practice panels sit behind the road barriers.
                    box(x,0,z-.5f,.095f,1.14f,.09f,0x383e38,true);
                    Vec centre=Score::centre((z<-20 ? 2 : 0)+(side>0));
                    box(centre.x,centre.y-Score::half,centre.z,2*Score::half,2*Score::half,
                        .065f,0xe4dfc6,true,8,Surface::panel);
                }
            }
            for (int i=-5;i<=5;++i) {
                float z=i*6.f;
                box(side*28.f,0,z,.15f,2.3f,.15f,0x404745,true);
                if (i<5) world.solids.push_back({{side*28.f-.02f,0,z},{side*28.f+.02f,2.25f,z+6}});
                if (i<5) for (float y:{.45f,1.6f,2.2f})
                    box(side*28.f,y,z+3,.04f,.045f,6,0x5c6259);
            }
        }
    }
};
} // namespace top::range
