// Public lake regression for tests/build.py and renamed mod copies. Exercise
// the headless mission, contact lattice and the data sent to both Vulkan views.
#include "../src/range/content.hpp"
#include "../src/range/surface_data.hpp"
#include <iostream>

using namespace top::range;
using namespace top::range::island;
using top::content::check;

static void motion() {
    Lighting sky;
    SessionAssets art;
    auto sample=[&](WaterMotion mode,int tick=0,const Weather* weather=nullptr){
        art.waterMotion=mode;
        sky.water(art,weather,tick,0);
        return sky.lakeMotion;
    };
    art.wind={};
    check(sample(WaterMotion::legacy)[2]<0,"Changed legacy waves");
    check(sample(WaterMotion::weather)[2]==0,"Still air produced waves");
    float strength=-1;
    for(auto state:{WaterMotion::glass,WaterMotion::calm,WaterMotion::breeze,WaterMotion::moderate,WaterMotion::chop}){
        auto p=sample(state);
        check(p[2]>strength && (state!=WaterMotion::glass || !p[2]),"Fixed water strength");
        strength=p[2];
    }
    auto layout=std::make_shared<WeatherLayout>();
    Weather weather;
    weather.layout=layout;
    layout->breezeZ=11;
    auto a=sample(WaterMotion::weather,133,&weather);
    check(a[0]==2 && a[2]==1 && a[3]==art.waveHeight,"Incorrect wind axis or crest bound");
    check(a==sample(WaterMotion::weather,133,&weather),"Pause drift");
    layout->breezeZ=-11;
    check(sample(WaterMotion::weather,0,&weather)[0]==6,"Wind reversal");
    layout->breezeZ=0;
    layout->clock.rate=1.f/3600;
    layout->fronts.push_back({0,0,11,0,1000,0,0,0,1.f/3600});
    check(sample(WaterMotion::weather,99,&weather)[2]==0,"Front arrived early");
    float arriving=sample(WaterMotion::weather,101,&weather)[2];
    check(arriving>0 && arriving<.3f && sample(WaterMotion::weather,415,&weather)[2]>.98f,"Wind ramp");
    art.ripple=0;
    check(sample(WaterMotion::breeze,10)==sample(WaterMotion::breeze,500),"Ripple rate did not freeze");
    art.waveScale=0;
    check(sample(WaterMotion::chop)[2]==0,"Zero strength still moves water");
}

int main(int argc,char** argv) {
    check(argc==3,"Expected mods directory and mission ID");
    motion();
    data::Library index("assets/package.json",argv[1],true,{}, {},true);
    data::Library session(index.catalog,argv[2],true,false);
    auto& mission=session.missions.at(argv[2]);
    mission.install();
    Scene scene(mission.layout,false);
    mission.prepare(scene);
    BindingScope scope(scene.world.definitions());
    auto& map=activeMap().plan.ground;
    check(!map.fetchRows.empty(),"Expected a directional lake");
    auto data=std::make_unique<SurfaceData>();
    unsigned fine=0,coarse=0,edges=0,shore=0;
    for(int width:{32,64}) for(int z=-128;z<0;z+=width) for(int x=-64;x<64;x+=width) {
        PatchKey key{x,z,width};
        auto grid=samplePatch(key);
        auto page=compilePatch(key,grid);
        for(size_t i=0;i+2<page->mesh.size();i+=3) {
            auto* p=page->mesh.data()+i;
            if(p->material==39 && p->colour.z>=0) for(int j:{1,2})
                check(std::abs(p->pos.y-p[j].pos.y)<.001f,"Water triangle fell to sea level");
        }
        data->preparePage(key,*page,nullptr);
        for(auto& item:data->staging) {
            auto& v=item.source;
            if(v.material!=39 || v.colour.z<0) continue;
            float u=v.pos.x+map.originX,t=v.pos.z+map.originZ;
            auto packed=map.lakeFetch(u,t);
            check(page->lake && v.pattern.x==1.f+float(packed),"Fetch lost on upload");
            if(!packed) continue;
            check(std::abs(map.level(u,t)-activeMap().roadLevel-v.pos.y)<.001f,"Different water level");
            if(width==32){
                ++fine;
                check(std::abs(scene.world.terrain.ground(v.pos.x,v.pos.z)+v.colour.x-v.pos.y)<.002f,"Contact depth mismatch");
                if(v.pos.x==x || v.pos.x==x+width || v.pos.z==z || v.pos.z==z+width){
                    check(!v.pattern.y,"Displaced patch boundary");
                    ++edges;
                } else if(v.pattern.y>0 && v.colour.x>0) ++shore;
            } else {++coarse; check(!v.pattern.y,"Displaced coarse lake mesh");}
        }
    }
    check(fine && coarse && edges && shore,"Incomplete wet coverage near launch");
    std::cout<<argv[2]<<" fine="<<fine<<" coarse="<<coarse<<" edges="<<edges<<" mobile="<<shore<<"\n";
}
