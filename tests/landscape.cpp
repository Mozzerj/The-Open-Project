// The island suite runs camera routes headlessly and optionally verifies Vulkan buffers.
// Landscape evaluates actual hierarchy demand while Terrain stays authoritative.
#include "../src/range/landscape.hpp"
#include "../src/range/frame.hpp"
#include "../src/range/forest.hpp"
#include <iostream>
#include "../src/peak_memory.hpp"
#ifdef TOP_LANDSCAPE_GPU
#include "../src/range/vulkan_renderer.hpp"
#include "../src/range/content.hpp"
#endif
using namespace top::range;
using namespace top::range::island;
static void checkBirch() {
    for(int lod=0;lod<=cardLevel;++lod) for(int v=0;v<3;++v) {
        auto bare=treeModel(2,lod,v);
        auto green=treeModel(2,lod,v,Broadleaf::summer);
        auto gold=treeModel(2,lod,v,Broadleaf::autumn);
        if(green.empty() || green.size()>bare.size() || gold.size()!=green.size())
            throw std::runtime_error("Birch triangle budget");
        for(size_t i=0;i<gold.size();++i) if(green[i].pos!=gold[i].pos)
            throw std::runtime_error("Tree moved between leaf phases");
    }
    // Check all colour mips sampled by the renderer against a blank trunk.
    // Neither season may change the silhouette, neighbour layers or UV limits.
    std::vector<unsigned char> a(14*349524);
    dressBirch(a.data(),14,Broadleaf::bare);
    if(std::any_of(a.begin(),a.end(),[](auto c){return c!=0;}))
        throw std::runtime_error("Bare crown changed");
    auto b=a;
    dressBirch(a.data(),14,Broadleaf::summer);
    dressBirch(b.data(),14,Broadleaf::autumn);
    int base=0;
    for(int n=256;n>0;n/=2) {
        int bytes=4*n*n,filled=0;
        for(int i=0;i<14*bytes;++i) {
            if((i<10*bytes || i>=12*bytes) && (a[base+i] || b[base+i]))
                throw std::runtime_error("Leaf escaped its atlas layer");
            if(i/bytes!=10 || i%4!=3) continue;
            if(a[base+i]!=b[base+i]) throw std::runtime_error("Crown mask changed");
            if(a[base+i]<128) continue;
            if(a[base+i-3]>=a[base+i-2] || b[base+i-3]<=b[base+i-2])
                throw std::runtime_error("Birch season colour");
            ++filled;
        }
        if(n>=32 && (filled<n*n*.31 || filled>n*n*.42))
            throw std::runtime_error("Birch mip coverage");
        base+=14*bytes;
    }
}
static void checkGroundCover() {
    Mesh stems;
    blade(stems,{5,120,4},{6,120,4},{5,120.75f,4},{1,1,1},120.f);
    if(stems.size()!=3 || stems[0].material!=17.25f || stems[1].material!=17.25f ||
       (stems[2].material-17.25f)*4!=.75f || stems[2].pos.y!=120.75f)
        throw std::runtime_error("Sparse root or blade height changed");
    for(int shape=0;shape<groundForms;++shape) {
        auto mesh=clumpModel(shape);
        if(mesh.empty() || mesh.size()%3) throw std::runtime_error("Incomplete ground cover");
        for(auto& v:mesh)
            if(!std::isfinite(v.pos.x) || !std::isfinite(v.pos.y) || !std::isfinite(v.pos.z) ||
               v.material!=(shape<=frond ? 50.5f : 50.f))
                throw std::runtime_error("Invalid ground cover vertex or bend classification");
    }
    // Six arched blades and eight straight blades reduce to six straight
    // ones. Width can change, but their root centres and tips must agree.
    auto full=clumpModel(tuft),low=clumpModel(shortTuft);
    if(full.size()!=26*3 || low.size()!=6*3) throw std::runtime_error("Grass triangle budget");
    for(int i=0;i<6;++i) {
        int j=i*9;
        Vec delta=full[j].pos+full[j+1].pos-low[3*i].pos-low[3*i+1].pos;
        if(infantry::length(delta)>1.e-6f || full[j+8].pos!=low[3*i+2].pos)
            throw std::runtime_error("Blade moved on detail change");
    }
    Lighting light;
    auto motion=[&](Vec wind,int tick) {
        if(light.environment(nullptr,{},wind,tick)!=wind) throw std::runtime_error("Vegetation changed wind");
        return light.grassMotion;
    };
    Vec wind{30,0,-40},gust=motion(wind,37);
    if(std::abs(std::hypot(gust.x,gust.y)-Lighting::maxGrassBend)>1.e-6f ||
       gust!=motion(wind,437) || gust==motion(wind,38) || motion({},0)!=Vec{})
        throw std::runtime_error("Grass wind limit or phase");
    auto settings=std::make_shared<SessionAssets>();
    settings->grassSway=0;
    auto profile=std::make_shared<Bindings>();
    profile->assets=settings;
    BindingScope scope(profile);
    if(motion(wind,0)!=Vec{}) throw std::runtime_error("Disabled grass moved");
}
int main() {
    checkBirch();
    checkGroundCover();
    // The last half-metre stratum can round to exactly 8 m before or
    // after adding the tile origin. All four corners must stay in h[5][5].
    for(int base:{-65536,-3936,-16,-8,0,552,65528}) {
        for(float raw:{0.f,3.15625f,7.5f,std::nextafter(8.f,0.f),8.f}) {
            float local=raw,world=clumpPosition(base,local);
            if(world<base || world>=base+8 || world!=base+local ||
               local<0 || int(local*.5f)+1>4)
                throw std::runtime_error("Ground cover left its tile");
            if(base+raw<base+8 && local!=raw)
                throw std::runtime_error("Interior ground cover moved");
        }
    }
#ifdef TOP_LANDSCAPE_GPU
    // Isolated static geometry pass. Settle the hierarchy before uploading,
    // then read back the same view twice to verify its resident buffers.
    data::Library library;
    auto& mission=library.missions.at(library.diagnostic("island"));
    mission.install();
    Scene scene(mission.layout);
    mission.prepare(scene);
    gpu::Device device;
    Renderer renderer(&device,scene.mesh,scene.world.forest);
#endif
    if(relative(Axis::split(-.25),Axis::split(256.25))!=-256.5f ||
       relative({9000000000001LL,.25},{9000000000000LL,255.75})!=.5f)
        throw std::runtime_error("Coordinate drift");
    auto terrain=surface();
    auto& plan=activeMap().plan;
    for(int z=-plan.half;z<plan.half;z+=edge) for(int x=-plan.half;x<plan.half;x+=edge) {
        float a=x-plan.origin.x+128,b=z-plan.origin.z+128;
        if(!terrain.contains(a,b) || !std::isfinite(terrain.ground(a,b))) throw std::runtime_error("Missing cell");
    }
    auto& catalogue=activeMap().landmarks;
    std::array<int,11> forms{};
    World world(terrain);
    for(auto& [key,cell]:catalogue.cells) for(auto& item:cell) {
        if(++forms[int(item.form)]!=1 || !item.solid()) continue;
        Vec c=item.centre();
        if(world.clear(c,1) || ray({c.x,item.bounds.hi.y+2,c.z},{0,-1,0},5,0)<0)
            throw std::runtime_error("Landmark collision missing");
    }
    for(int count:forms) if(!count) throw std::runtime_error("Missing population class");
    std::cout<<"placements";
    for(auto n:forms) std::cout<<' '<<n;
    std::cout<<std::endl;
    // Screen every road, including water crossings. This checks a 3 m
    // corridor at 4 m intervals, not a substitute for driving every route.
    int links=0;
    float grade=0;
    for(auto [a,b,river]:plan.links) {
        if(river) continue;
        ++links;
        float distance=std::hypot(float(b.x-a.x),float(b.z-a.z)),last=0;
        for(int i=0;i<distance;i+=4) {
            float t=i/distance;
            float x=std::lerp(float(a.x),float(b.x),t)-plan.origin.x;
            float z=std::lerp(float(a.z),float(b.z),t)-plan.origin.z;
            float y=terrain.ground(x,z);
            if(i) grade=std::max(grade,std::abs(y-last)/4);
            last=y;
            catalogue.nearby({x,y,z},[&](Box box){
                if(x>=box.lo.x-1.5f && x<=box.hi.x+1.5f && z>=box.lo.z-1.5f && z<=box.hi.z+1.5f)
                    throw std::runtime_error("Road obstructed");
            });
        }
    }
    if(grade>.15f) throw std::runtime_error("Road grade");
    std::cout<<"road_links="<<links<<" maximum_grade="<<grade<<std::endl;
    if(plan.flights.empty()) throw std::runtime_error("No flight routes");
    {
        Landscape land;
        for(auto& route:plan.flights) {
            for(int i=0;i<route.frames;i+=8) {
                auto p=flightView(route,i);
                auto eye=p.camera();
                if(!std::isfinite(eye.y) || !terrain.contains(eye.x,eye.z))
                    throw std::runtime_error("Bad camera position");
                auto& visible=land.update(eye,p.gaze(),p.earAxis(),16.f/9,1080/1.24f,10000,3);
                // The ground directly below a high horizontal view can
                // legitimately be culled. Probe inside the lower frustum.
                auto probe=eye+p.gaze()*(1.55f*route.altitude);
                bool covered=std::max(std::abs(probe.x),std::abs(probe.z))<=koivu::radius;
                for(auto& [key,page]:visible)
                    covered|=key.x<=probe.x && probe.x<key.x+key.width && key.z<=probe.z && probe.z<key.z+key.width;
                if(!covered) throw std::runtime_error("Missing flight ground "+route.name);
            }
            std::cout<<"route="<<route.name<<" peak_bytes="<<top::peak_resident_bytes()<<std::endl;
        }
    }
    for(int distance:{5000,10000,15000,25000,0}) {
        auto start=std::chrono::steady_clock::now();
        Landscape land;
        Vec eye{0,850,0},forward=infantry::unit(Vec{0,-.3f,1}),right{-1,0,0};
        auto begin=start;
        int polls=0;
        for(;;) {
            auto& pages=land.update(eye,forward,right,16.f/9,1080/1.24f,float(distance),3);
            if(pages.empty()) throw std::runtime_error("Empty fallback");
            if(!land.waiting()) {
                auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
                auto count=pages.size();
                if(land.update(eye,forward,right,16.f/9,1080/1.24f,float(distance),3).size()!=count)
                    throw std::runtime_error("Unstable page selection");
                size_t triangles=0;
                for(auto& entry:pages) triangles+=entry.second->mesh.size()/3;
                std::cout<<"distance="<<distance<<" patches="<<count<<" triangles="<<triangles
                         <<" cold_s="<<elapsed<<std::endl;
#ifdef TOP_LANDSCAPE_GPU
                Player observer;
                observer.feet=eye;
                observer.eye=0;
                observer.yaw=infantry::pi;
                observer.pitch=-std::atan(.3f);
                observer.armed=false;
                Score score;
                EffectFrame effects;
                RenderFrame frame{observer,{},score,false,false,0,0,{},{},0,0,effects};
                frame.scenery=&pages;
                renderer.draw(frame,1920,1080);
                auto reference=renderer.capture(1920,1080);
                renderer.draw(frame,1920,1080);
                auto repeat=renderer.capture(1920,1080);
                auto stats=renderer.stats(true);
                if(reference!=repeat || stats.landscapeUpload || stats.landscapeTiles!=count)
                    throw std::runtime_error("Unstable GPU residency");
                std::cout<<"landscape_bytes="<<stats.landscapeBytes<<" draws="<<stats.calls
                         <<" gpu_ms="<<stats.gpuMs<<std::endl;
#endif
                break;
            }
            if(++polls>20000) throw std::runtime_error("Refinement timeout");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        for(int i=0;i<128;++i) {
            eye.z=float(i*256-plan.half-plan.origin.z);
            eye.y=terrain.ground(eye.x,eye.z)+850;
            auto& pages=land.update(eye,{0,-1,0},right,1.8f,870,float(distance),3);
            // Cell ownership includes its minimum and excludes its maximum.
            bool covered=eye.z>=-koivu::radius && eye.z<koivu::radius;
            for(auto& [key,page]:pages) {
                if(key.x<=eye.x && eye.x<key.x+key.width && key.z<=eye.z && eye.z<key.z+key.width)
                    covered=true;
            }
            if(!covered) throw std::runtime_error("Traversal gap at "+std::to_string(eye.z));
        }
    }
}
