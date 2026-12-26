// Standalone foliage benchmark for engine developers. Use the player package
// and the same placement and Vulkan paths as gameplay, without ticking a mission.
#include "../src/range/client.hpp"
#include "../src/game/ui/menu_scene.hpp"
using namespace top::range;

static void measure(SurfaceData& data,std::string_view name,const Player& p,Vec sun) {
    auto begin=ProfileClock::now();
    data.place(p.camera(),p.gaze(),p.earAxis(),16.f/9,sun,p.observing?Player::zoom:1.f);
    double ms=millisecondsSince(begin);
    uint64_t totals[3]{};
    int trees=0;
    for(int i=0;i<treeGroups;++i) {
        auto& g=data.groups[i];
        trees+=g.visible;
        int species=groupSpecies(i);
        if(g.visible || g.casters[1] || g.casters[0]) {
            std::cout<<name<<" species="<<species<<" lod="<<i/variants<<" variant="<<i%variants;
            for(int layer=-1;layer<=1;++layer) {
                auto triangles=uint64_t(g.count/3)*g.instances(layer);
                totals[layer+1]+=triangles;
                std::cout<<" "<<triangles;
            }
            std::cout<<'\n';
        }
    }
    std::cout<<"TOTAL "<<name<<" "<<trees<<" "<<totals[0]<<" "<<totals[1]<<" "<<totals[2]<<" "<<ms<<std::endl;
}
int main(int argc,char** argv) try {
    if(argc<2) throw std::runtime_error("Expected package manifest and optional capture prefix");
    data::Library lib(argv[1]);
    {
        backdrop::Scene preview({lib.catalog,lib.catalog.lookup("core.winter_track","menu_scene")},{});
        BindingScope bind(preview.pin);
        SurfaceData data;
        data.prototypes(preview.forest);
        auto frame=preview.frame(0);
        measure(data,"menu",frame.player,frame.lighting.sunlight());
    }
    auto& mission=lib.missions.at("bothnia.explore");
    BindingScope selected(mission.resolve());
    Scene scene(mission.layout);
    mission.prepare(scene);
    SurfaceData data;
    data.prototypes(scene.world.forest);
    Player p;
    p.armed=false;
    Lighting sky{15};
    p.feet={0,scene.world.terrain.ground(0,0),0};
    p.eye=1.68f;
    measure(data,"ground",p,sky.sunlight());
    p.yaw=infantry::pi;
    measure(data,"turn",p,sky.sunlight());
    p.observing=true;
    measure(data,"scope",p,sky.sunlight());
    p.observing=false;
    p.feet.y+=350;
    p.pitch=-1.17f;
    measure(data,"flight",p,sky.sunlight());
    if(argc<3) return 0;
    gpu::Device device;
    device.offscreen=true;
    Score score;
    EffectFrame fx;
    RenderFrame frame{p,{},score,false,false,0,0,{},{},0,0,fx,sky};
    auto capture=[&](gpu::Renderer& renderer,const std::string& label) {
        auto pixels=renderer.capture(1280,720);
        std::ofstream out(std::string(argv[2])+label+".ppm",std::ios::binary);
        out<<"P6\n1280 720\n255\n";
        for(int y=719;y>=0;--y) for(int x=0;x<1280;++x)
            out.write(reinterpret_cast<char*>(&pixels[4*(y*1280+x)]),3);
        if(!out) throw std::runtime_error("Unable to write forest image");
    };
    {
        gpu::Renderer renderer(&device,scene.mesh,scene.world.forest);
        island::Landscape land;
        for(std::string label:{"flight","ground","scope"}) {
            if(label=="ground") {p.feet.y-=350; p.pitch=0;}
            p.observing=label=="scope";
            float zoom=p.observing?Player::zoom:1.f;
            auto deadline=ProfileClock::now()+std::chrono::seconds(45);
            do {
                frame.scenery=&land.update(p.camera(),p.gaze(),p.earAxis(),16.f/9,720/1.24f,10000,3,zoom);
                if(ProfileClock::now()>deadline) throw std::runtime_error("Landscape did not settle");
                if(land.waiting()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
            } while(land.waiting());
            renderer.draw(frame,1280,720);
            capture(renderer,label);
            for(int i=0;i<5;++i) {
                auto start=ProfileClock::now();
                renderer.draw(frame,1280,720);
                renderer.finishPreview();
                std::cout<<"DRAW "<<label<<" "<<renderer.stats(false).triangles<<" "<<millisecondsSince(start)<<std::endl;
            }
        }
        frame.scenery=nullptr;
        p.observing=false;
    }
    auto grove=std::make_shared<std::vector<Tree>>();
    for(int i=0;i<4;++i) grove->push_back({{(i-1.5f)*7,0,-19},1,0,i});
    auto fixture=std::make_shared<Bindings>();
    auto art=std::make_shared<SessionAssets>(assets());
    art->regional=false;
    fixture->assets=art;
    BindingScope local(fixture);
    gpu::Renderer renderer(&device,{},grove);
    p.yaw=0; p.feet={}; p.pitch=.29f;
    for(int i=0;i<3;++i) {
        if(i==1) {p.feet={-10.5f,0,-14};p.pitch=.45f;}
        if(i==2) {p.feet={0,0,22};p.pitch=.15f;}
        renderer.draw(frame,1280,720);
        capture(renderer,std::to_string(i));
    }
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
