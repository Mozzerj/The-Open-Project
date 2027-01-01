// range_gl.cpp uses this to check the shared GL and Vulkan material path.
// Send a tiny compiled model through real vertex packing, skinning and shading.
// The lower panels use the same actor coordinate stream as cloth and paint.
#pragma once
namespace top::range {
template<class Resolver>
void materialProbe(Resolver backend) {
    constexpr int width=256,height=128;
    Player eye;
    eye.pitch=0;
    Vec centre=eye.camera()-Vec{0,0,1/.62f};
    auto files=std::make_shared<SessionAssets>();
    auto pin=std::make_shared<Bindings>();
    pin->assets=files;
    BindingScope scope(pin);
    constexpr model::Matrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    std::vector<infantry::BodyVertex> panels;
    for(int i=0;i<4;++i) {
        bool textured=i<2,skinned=i%2;
        auto asset=std::make_shared<model::Asset>();
        auto& node=asset->nodes.emplace_back();
        node.local=node.world=identity;
        auto& colour=asset->materials.emplace_back();
        if(textured) {
            // 2 x 2 opaque RGB PNG. The first row is red and green, then blue and white.
            asset->images.push_back({
                137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,2,
                0,0,0,253,212,154,115,0,0,0,18,73,68,65,84,120,156,99,248,207,192,192,
                0,194,12,255,129,0,0,31,238,5,251,11,217,104,139,0,0,0,0,73,69,78,68,174,66,96,130});
            colour.images[0]=0;
        }
        auto& face=asset->levels[0].emplace_back();
        for(int j=0;j<4;++j) {
            float u=float(j%2),v=float(j/2);
            face.vertices.push_back({{u-.5f,v,0},{0,0,1},{u,v},{}});
        }
        face.indices={0,1,2,2,1,3};
        if(skinned) {
            node.skin=0;
            asset->skins.push_back({{0},{identity}});
            face.influences.resize(4);
            for(auto& influence:face.influences) influence.weight[0]=65535;
        }
        auto& instance=files->models.emplace_back();
        instance.at=centre+Vec{i-1.5f,0,0};
        instance.asset=asset;
        for(auto j:face.indices) {
            auto p=face.vertices[j].position;
            panels.push_back({instance.at+p-Vec{0,1,0},{.5f,.5f,.5f},
                              i<2 ? 10.f : 32.f,i%2 ? Vec{} : p});
        }
    }
    Renderer draw(backend,Mesh{});
    Score score;
    EffectFrame effects;
    draw.draw({eye,{},score,false,false,0,-1,panels,{},1,0,effects},width,height);
    auto image=draw.capture(width,height);
    auto channel=[&](int x,int y,int c){return int(image[4*(x+width*y)+c]);};
    // Each square covers 64 pixels in each dimension. Sample near the
    // texel centres, allowing a little cross-channel lighting and filtering.
    for(int i=0;i<4;++i) for(int j=0;j<4;++j) {
        int x=64*i+16+32*(j%2),y=80+32*(j/2);
        for(int k=0;k<3;++k) {
            int value=channel(x,y,k);
            bool bright=i>=2 || j==3 || k==j;
            if(bright ? value<=100 : value>=75)
                throw std::runtime_error("Wrong material colour on panel "+std::to_string(i)+
                                         " quadrant "+std::to_string(j));
        }
    }
    // Compare local XYZ with a constant-coordinate neighbour, away from
    // the edges. A dropped coordinate makes the two panels almost identical.
    for(int i:{0,2}) {
        int changed=0;
        for(int x=6;x<58;++x) for(int y=6;y<58;++y)
            if(std::abs(channel(64*i+x,y,0)-channel(64*i+x+64,y,0))>6) ++changed;
        if(changed<=100) throw std::runtime_error(i ? "Missing vehicle paint coordinates" : "Missing cloth coordinates");
    }
    std::cout<<"PASS material coordinates on static and skinned models, cloth and paint\n";
}
}
