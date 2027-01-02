// gr05_ground runs this on the normal Vulkan path. Build identical flat
// patches with rutMesh so height, shadows and rain cannot fake a wear signal.
#pragma once
namespace top::range {
inline bool terrainWearProbe(gpu::Device* device) {
    SoilMap map;
    map.half=256;
    map.side=2;
    map.habitats.resize(4);
    Soil soil;
    soil.area.map=&map;
    auto base=std::make_shared<island::Patch>();
    Vec a{},b{2,0,0},c{2,0,2},d{0,0,2};
    for(auto p:{a,c,b,a,d,c}) base->mesh.push_back({p,{1,1,1},26});
    auto sample=[&](float tint,int packing) {
        for(auto& v:base->mesh) v.colour.x=tint;
        for(int z=7;z<=13;++z) for(int x=7;x<=13;++x) {
            auto [tile,index]=soil.address({x*.1f,0,z*.1f});
            soil.record(tile,index,{0,packing});
        }
        auto page=island::rutMesh({0,0,32},base,soil);
        Scene trial(Scene::Empty{});
        Presentation view(device,trial.world,trial.collision,page->mesh);
        Player p;
        p.eye=0;
        p.feet={1,1,1};
        p.pitch=-infantry::pi*.5f;
        constexpr int w=256,h=144;
        view.draw(p,w,h,false,{},{},false,{},false);
        auto pixels=view.capture(w,h);
        int red=0;
        for(int z=h/2-16;z<h/2+16;++z) for(int x=w/2-16;x<w/2+16;++x)
            red+=pixels[4*(z*w+x)];
        return red/1024.f;
    };
    float dry=sample(1,100),control=sample(.75f,100),worn=sample(.75f,780);
    std::cout<<"Vulkan soil red, dry "<<dry<<" moisture control "<<control<<" worn "<<worn<<'\n';
    return std::abs(dry-control)<1 && worn+5<control;
}
}
