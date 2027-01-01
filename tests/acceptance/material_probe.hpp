// range_gl.cpp uses this to check the shared GL and Vulkan material path.
// Send a tiny compiled model through real vertex packing, skinning and shading.
// The lower panels use the same actor coordinate stream as cloth and paint.
#pragma once
namespace top::range {
// Exercise the host fallback with odd edges and one-pixel tails. All
// lower levels share the Vulkan staging order, ending with one texel.
inline void checkModelLevels(ModelPixels pixels) {
    pixels.buildLevels();
    for(int k=0;k<3;++k) if(std::abs(int(pixels.rgba[16+k])-188)>1)
        throw std::runtime_error("Mip colour average must be in linear light");
    auto check=[&](unsigned w,unsigned h) {
        pixels.width=w; pixels.height=h;
        pixels.rgba.assign(4*w*h,255);
        pixels.buildLevels();
        size_t texels=1;
        while(w*h>1) {
            texels+=w*h;
            w=std::max(1u,w>>1); h=std::max(1u,h>>1);
        }
        if(pixels.rgba.size()!=texels*4 ||
           !std::all_of(pixels.rgba.begin(),pixels.rgba.end(),[](auto c){return c==255;}))
            throw std::runtime_error("Model mip chain stopped early or lost an edge");
    };
    check(1,1);check(1,17);check(23,1);check(3,5);check(512,342);check(512,768);
}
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
    // Move the same camera to this row after the original checks. Six
    // neighbouring primitives share one image but select different samplers.
    auto strip=std::make_shared<model::Asset>();
    checkModelLevels(ModelPixels(files->models[0].asset->images[0]));
    strip->nodes=files->models[0].asset->nodes;
    strip->images=files->models[0].asset->images;
    auto square=[&](float x,float y,float size,model::Wrap wrap,float u,float v,float tiles) {
        auto& face=strip->levels[0].emplace_back();
        face.material=unsigned(strip->materials.size());
        auto& m=strip->materials.emplace_back();
        m.images[0]=0;
        m.sampler.s=wrap;
        for(int j=0;j<4;++j) {
            float a=float(j%2),b=float(j/2);
            face.vertices.push_back({{x+size*a,y+size*b,0},{0,0,1},{u+tiles*a,v+tiles*b},{}});
        }
        face.indices={0,1,2,2,1,3};
    };
    for(int i=0;i<3;i++) for(int row=0;row<2;row++)
        square(-2.f+i*.5f,row*.5f,.5f,model::Wrap(i),row ? 1.75f : -.25f,.25f,0);
    // This footprint covers multiple complete tiles per pixel.
    square(-.5f,0,1,model::Wrap::repeat,-25,-25,99);
    square(.5f,0,1,model::Wrap::repeat,.75f,.75f,0);
    strip->materials.back().colour={.25f,.025f,.5f,1.f};
    auto& instance=files->models.emplace_back();
    instance.asset=strip;
    instance.at=centre+Vec{6,0,0};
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
    eye.feet.x+=6;
    auto render=[&](Renderer& renderer) {
        renderer.draw({eye,{},score,false,false,0,-1,panels,{},1,0,effects},width,height);
        return renderer.capture(width,height);
    };
    image=render(draw);
    for(int i=0;i<3;i++) for(int row=0;row<2;row++) {
        bool green=i==0 || (i==1 && row);
        int x=16+32*i,y=80+32*row;
        if(channel(x,y,green)<100 || channel(x,y,!green)>75)
            throw std::runtime_error("Wrong repeat, clamp or mirrored model sample");
    }
    int r=channel(192,96,0),g=channel(192,96,1),b=channel(192,96,2);
    std::cout<<"Model linear factor swatch "<<r<<" "<<g<<" "<<b<<std::endl;
    if(r<124 || r>136 || g<40 || g>58 || b<163 || b>178)
        throw std::runtime_error("Incorrect linear glTF factors");
#ifdef TOP_VULKAN
    // Both slots must bind the same immutable images and sampler identities.
    auto before=workStats.deviceCopies;
    Renderer other(backend,Mesh{},{},&draw);
    if(workStats.deviceCopies!=before || render(other)!=image)
        throw std::runtime_error("Shared slot copied textures or changed output");
#endif
    eye.feet.x+=.003f;
    auto next=render(draw);
    int change=0;
    for(int y=70;y<120;++y) for(int x=102;x<154;++x)
        change+=std::abs(channel(x,y,0)-next[4*(x+width*y)]);
    if(change>52*50 || channel(128,96,0)<140)
        throw std::runtime_error("Minified texture changed during a subpixel shift");
    std::cout<<"PASS material coordinates on static and skinned models, cloth and paint\n";
}
}
