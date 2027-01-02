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
// A moving sun changes the caster suffix. The surrounding view, the optic
// copy and the GPU's root list must still match a full rebuild.
static void checkSunMotion(SurfaceData& data,Player eye) {
    Score score;
    EffectFrame fx;
    eye.observing=true;
    RenderFrame frame{eye,{},score,true,false,0,0,{},{},0,0,fx};
    auto place=[&] {
        size_t bytes=0;
        data.vegetation(frame,16.f/9,[&](int,const auto*,size_t n){bytes+=n;});
        return bytes;
    };
    for(bool indirect:{true,false}) {
        data.indirectCrowns=indirect;
        data.lastView.reset();
        frame.lighting.hour=12;
        place();
        frame.lighting.hour=16;
        place();
        if(data.projectionChanged) throw std::runtime_error("Sun invalidated colour projection");
        auto cached=data.groups;
        auto roots=data.farRoots;
        data.lastView.reset();
        place();
        for(size_t i=0;i<cached.size();++i) {
            auto& a=cached[i]; auto& b=data.groups[i];
            if(a.visible!=b.visible || a.casters!=b.casters || a.lens!=b.lens || a.placements!=b.placements)
                throw std::runtime_error("Sun-only instance list differs from full placement");
        }
        for(size_t i=0;i<roots.size();++i)
            if(!std::ranges::equal(std::as_bytes(std::span(roots[i])),std::as_bytes(std::span(data.farRoots[i]))))
                throw std::runtime_error("Distant crown projection changed");
        eye.yaw+=.2f;
        place();
        if(!data.projectionChanged) throw std::runtime_error("Stale projection after turn");
    }
    // Compare both shared lists with each light rendered alone. Changing
    // only the flare must update its casters while leaving the optic alone.
    island::Understory cover;
    auto at=eye.camera()-Vec{0,1,0};
    cover[{int(std::floor(at.x/8))*8,int(std::floor(at.z/8))*8}].push_back({at,{1,1,0},island::tuft});
    frame.understory=&cover;
    auto shadow=[&](int layer) {
        std::vector<std::vector<SurfaceData::Plant>> poses;
        for(auto& g:data.groups) {
            auto first=g.placements.begin()+g.offset(layer);
            poses.emplace_back(first,first+g.instances(layer));
        }
        return poses;
    };
    Vec moon{.6f,.8f,0},east{0,.8f,.6f},west{0,.8f,-.6f};
    frame.lighting=Lighting{0};
    frame.lighting.moon.light=1;
    auto single=[&](Vec light) {
        frame.lighting.moon.direction=light;
        place();
        return shadow(0);
    };
    auto first=single(east),second=single(west),primary=single(moon);
    auto main=shadow(-1),optic=shadow(-2);
    auto inactive=[&](int layer) {
        return std::ranges::all_of(data.groups,[&](const auto& group){return !group.casters[layer];});
    };
    if(!inactive(1)) throw std::runtime_error("Moon prepared a far layer");
    if(assets().detailRange>1 && primary[treeGroups+island::tuft].empty())
        throw std::runtime_error("Missing grass shadow fixture");
    for(auto flare:{east,west}) {
        frame.lighting.nightCaster=flare;
        place();
        auto maps=SurfaceData::regions(at,moon,flare);
        if(data.projectionChanged || shadow(0)!=primary || shadow(1)!=(flare==east ? first : second) ||
           maps[0]!=SurfaceData::regions(at,moon)[0] || maps[1]!=SurfaceData::regions(at,flare)[0])
            throw std::runtime_error("Shared foliage shadows differ from single-light near maps");
    }
    frame.lighting.moon.direction=east;
    place();
    if(data.projectionChanged || shadow(0)!=first || shadow(1)!=second)
        throw std::runtime_error("Moon moved during a flare");
    frame.lighting.nightCaster={};
    place();
    if(!inactive(1) || shadow(0)!=first)
        throw std::runtime_error("Stale casters after flare release");

    // Identical directions can require different ranges. Compare the
    // returning light with a fresh placement, including the scope suffix.
    frame.lighting.moon={};
    frame.lighting.nightCaster=east;
    place();
    if(data.projectionChanged || shadow(0)!=first || data.lastView->layers!=2)
        throw std::runtime_error("Flare did not restore both ranges");
    auto far=shadow(1);
    frame.lighting.nightCaster={};
    place();
    if(!inactive(0) || !inactive(1) || !data.coverCasters.empty() || shadow(-1)!=main || shadow(-2)!=optic)
        throw std::runtime_error("Darkness retained casters or changed colour lists");
    frame.lighting.hour=1;
    if(place() || data.projectionChanged) throw std::runtime_error("Dark sky invalidated stationary foliage");
    frame.lighting.nightCaster=east;
    place();
    if(shadow(0)!=first || shadow(1)!=far || shadow(-1)!=main || shadow(-2)!=optic)
        throw std::runtime_error("Stale foliage on returning flare");
    frame.lighting=Lighting{12};
    place();
    auto dayNear=shadow(0),dayFar=shadow(1);
    data.lastView.reset();
    place();
    if(shadow(0)!=dayNear || shadow(1)!=dayFar || shadow(-1)!=main || shadow(-2)!=optic || place())
        throw std::runtime_error("Returning sunlight differs from fresh placement");
    data.lastCover.reset();
}
int main(int argc,char** argv) try {
    if(argc<2) throw std::runtime_error("Expected package manifest and optional capture prefix");
    if(argc==5 || argc>6) throw std::runtime_error("Provide both a Mods directory and a mission ID");
    data::Library lib(argv[1],argc==6 ? argv[4] : "");
    {
        backdrop::Scene preview({lib,"core.winter_track"},{});
        BindingScope bind(preview.pin);
        SurfaceData data;
        data.prototypes(preview.forest);
        auto frame=preview.frame(0);
        measure(data,"menu",frame.player,frame.lighting.sunlight());
    }
    auto mission=lib.missions.at(argc==6 ? argv[5] : "bothnia.explore");
    // Match the live menu atmosphere while keeping the playable map and its
    // physical weather. This comparison never changes the published mission.
    std::string_view mode=argc>3 ? argv[3] : "";
    bool matched=mode=="matched" || mode=="matched-diagnostic";
    bool films=mode=="films";
    bool edges=mode=="edges" || films;
    bool published=mode=="staged" || edges || mode=="survey" || mode=="published" || mode=="published-diagnostic";
    Lighting sky{15};
    if(matched) {
        backdrop::Definition reference(lib,"core.winter_track");
        mission.paths.visibilityMetres=reference.art.visibilityMetres;
        mission.paths.overcast=reference.art.overcast;
        sky=reference.sky;
    }
    if(published) sky={mission.hour,mission.paths.exposure,mission.azimuth};
    BindingScope selected(mission.resolve());
    Scene scene(mission.layout);
    mission.deformable=true; // This probe explicitly exercises physical ground.
    mission.prepare(scene);
    SurfaceData data;
    data.prototypes(scene.world.forest);
    Player p;
    p.armed=false;
    p.feet={0,scene.world.terrain.ground(0,0),0};
    p.eye=1.68f;
    measure(data,"ground",p,sky.sunlight());
    p.yaw=infantry::pi;
    measure(data,"turn",p,sky.sunlight());
    p.observing=true;
    measure(data,"scope",p,sky.sunlight());
    checkSunMotion(data,p);
    p.observing=false;
    p.feet.y+=350;
    p.pitch=-1.17f;
    measure(data,"flight",p,sky.sunlight());
    if(argc<3) return 0;
    gpu::Device device;
    device.offscreen=true;
    // Exercise discrete copy/barrier handling on a unified software device.
    if(mode=="staged") device.discrete=true;
    device.measureWorld=mode.ends_with("diagnostic") || mode=="staged";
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
        Soil soil;
        soil.start(scene.world.soilArea);
        if(matched) frame.lighting.conditions(soil.weather);
        std::vector<std::string> views{"flight","ground","scope","prone","vehicle","travel","verge","pip","return"};
        if(mode=="survey") views={"ahead","right","back","left","start","bend","rise"};
        // Revisit the same bank after crossing pages and rotating the eye.
        // Select the milder track from authored spans so mods can run this too.
        if(edges) views={"edge","step","turnback","maintained","again"};
        if(films) views={"dry","frozen","mixed","wet","drained"};
        for(auto& label:views) {
            if(films) {
                // Hold all geometry, illumination and snow fixed. Only
                // vary the phase and supply in this isolated test scene.
                for(auto& cell:soil.weather.cells) {
                    cell.pond=label=="wet" ? 4.f : label=="mixed" ? 2.f : 0.f;
                    cell.ice=label=="frozen" ? 4.f : label=="mixed" ? 2.f : 0.f;
                }
            }
            if(edges) {
                float x=0,z=label=="step" ? -5.f : 0;
                p.yaw=label=="turnback" ? 0.f : infantry::pi;
                if(label=="maintained") {
                    auto& map=island::activeMap().plan.ground;
                    auto& routes=map.routes;
                    auto line=std::find_if(routes.spans.begin(),routes.spans.end(),[&](const auto& span){
                        auto& s=routes.sections[span.section];
                        return s.rut && ((s.snowEdge>0 && s.snowEdge<s.width*.1f) || (s.rutSnow<1 && !s.variation));
                    });
                    if(line==routes.spans.end()) throw std::runtime_error("No narrow snow margin in survey");
                    x=line->x+.5f*line->dx-map.originX;
                    z=line->z+.5f*line->dz-map.originZ;
                    p.yaw=std::atan2(line->dx,line->dz);
                }
                p.feet={x,scene.world.terrain.ground(x,z),z};
                p.pitch=-.30f;
            }
            if(mode=="survey") {
                float z=label=="start" ? -166 : label=="bend" ? 450 : label=="rise" ? -420 : 0;
                p.feet={0,scene.world.terrain.ground(0,z),z};
                p.yaw=label=="right" ? .5f*infantry::pi : label=="back" ? 0 : label=="left" ? 1.5f*infantry::pi : infantry::pi;
                p.pitch=-.08f;
            }
            if(label=="travel") {
                for(int j=0;j<45;++j) {
                    float z=.2f*j;
                    for(float x:{-.82f,.82f})
                        soil.submit({{x,0,z},{0,0,1},.66f,.48f,18000,1,.18f});
                    if(j%3==0) soil.submit({{0,0,z},{0,0,1},.26f,.13f,900,0,.25f});
                    soil.commit();
                }
                if(soil.tiles.empty()) throw std::runtime_error("Missing test contacts");
                std::cout<<"CONTACT "<<soil.tiles.size()<<" "<<soil.save().size()<<std::endl;
            }
            if(label=="verge") {
                p.feet={-12,scene.world.terrain.ground(-12,0),0};
                p.eye=.55f;
                p.pitch=-.36f;
            }
            if(label=="ground") {p.feet.y-=350; p.pitch=0;}
            if(label=="prone") {p.eye=.29f;p.pitch=-.24f;}
            if(label=="vehicle") {p.eye=2.8f;p.pitch=-.48f;}
            frame.pip=label=="pip";
            if(frame.pip || label=="return") {
                p.feet={0,scene.world.terrain.ground(0,0),0};
                p.pitch=0; p.eye=1.68f;
            }
            if(published) {
                frame.lighting=sky;
                frame.lighting.environment(&soil.weather,p.camera(),assets().wind,
                                           soil.environmentTicks,assets().overcast);
                fx.particles.clear();
                fx.snowfall(soil.weather,p.camera(),0,assets().snowflakes);
            }
            p.observing=label=="scope" || frame.pip;
            float zoom=p.observing?Player::zoom:1.f;
            auto deadline=ProfileClock::now()+std::chrono::seconds(45);
            do {
                frame.scenery=&land.update(p.camera(),p.gaze(),p.earAxis(),16.f/9,720/1.24f,10000,3,zoom,&soil,frame.pip ? 1.f : 0.f);
                if(ProfileClock::now()>deadline) throw std::runtime_error("Landscape did not settle");
                if(land.waiting()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
            } while(land.waiting());
            if(frame.pip) {
                auto& split=frame.scenery->split;
                size_t parents=0,leaves=0;
                for(auto [key,use]:split) {
                    if(!frame.scenery->contains(key) || key.layer)
                        throw std::runtime_error("Invalid split page");
                    if(use==island::ViewUse::surround) {++parents;continue;}
                    ++leaves;
                    unsigned owners=0;
                    for(auto [other,which]:split)
                        if(which==island::ViewUse::surround && key.x>=other.x && key.z>=other.z &&
                           key.x+key.width<=other.x+other.width && key.z+key.width<=other.z+other.width) ++owners;
                    if(owners!=1) throw std::runtime_error("Unpaired optic leaf");
                }
                if(assets().regional && assets().landscapeRange>=10000 && (!parents || !leaves))
                    throw std::runtime_error("Expected independent optic terrain");
                std::cout<<"OPTIC parents "<<parents<<" leaves "<<leaves<<std::endl;
            }
            if(!frame.pip && !frame.scenery->split.empty())
                throw std::runtime_error("Leaked optic selection");
            frame.understory=&land.understory();
            frame.coverRevision=land.coverRevision();
            frame.marks=&soil;
            resetWorkStats();
            renderer.draw(frame,1280,720);
            capture(renderer,label);
            if(device.measureWorld) {
                auto& w=workStats;
                if(w.mappedLocal+w.mappedHost!=w.bytes || !w.uniformWrites)
                    throw std::runtime_error("Vulkan write accounting mismatch");
                std::cout<<"TRANSFER "<<label<<" "<<w.bytes<<" "<<w.deviceCopies<<" "<<w.uniformWrites
                         <<" "<<w.pageHits<<" "<<w.pageSaved<<" "<<w.partialSaved<<" "
                         <<w.plantSaved<<" "<<w.gridSaved<<std::endl;
            }
            if(edges || mode=="survey") continue;
            std::array<uint64_t,4> count{};
            for(auto& [key,page]:*frame.scenery)
                count[std::clamp(key.layer,0,3)]+=island::drawSize(*frame.scenery,key,*page)/3;
            auto stats=renderer.stats(false);
            if(label=="travel" && (stats.treesMs!=0 || (stats.clumpTriangles && !stats.instanceBytes)))
                throw std::runtime_error("Local contacts should refresh only ground cover");
            if(device.measureWorld) {
                std::cout<<"UPDATE "<<label<<" "<<stats.treesMs<<" "<<stats.coverMs<<" "<<stats.instanceBytes<<std::endl;
                // Simulate a world revision with no changes to resident cells.
                if(label=="vehicle") ++soil.revision;
            }
            std::cout<<"DRAWN "<<label;
            for(auto v:stats.pageTriangles) std::cout<<" "<<v;
            std::cout<<" "<<stats.clumpTriangles<<std::endl;
            std::cout<<"PAGES "<<label;
            for(auto v:count) std::cout<<" "<<v;
            std::cout<<" "<<stats.landscapeBytes<<" "<<stats.landscapeUpload<<std::endl;
            for(int i=0;i<5;++i) {
                auto start=ProfileClock::now();
                renderer.draw(frame,1280,720);
                renderer.finishPreview();
                auto elapsed=millisecondsSince(start);
                auto r=renderer.stats(false);
                if(r.landscapeUpload) throw std::runtime_error("Stationary terrain uploaded again");
                if(r.instanceBytes) throw std::runtime_error("Stationary vegetation was uploaded again");
                std::cout<<"DRAW "<<label<<" "<<r.triangles<<" "<<elapsed<<std::endl;
                if(device.measureWorld) {
                    std::cout<<"COST "<<label<<" "<<r.treesMs<<" "<<r.coverMs<<" "<<r.instanceBytes;
                    for(auto ms:r.worldMs) std::cout<<" "<<ms;
                    for(auto value:r.invocations) std::cout<<" "<<value;
                    std::cout<<std::endl;
                }
            }
        }
        if(mode=="staged") {
            // Return to the exact same patch, then replace a single quad
            // without changing its topology. Check transfer accounting.
            island::PatchKey key{0,-192,32};
            auto original=island::compilePatch(key,island::samplePatch(key));
            island::Pages pages;
            frame.scenery=&pages;
            auto render=[&] {
                resetWorkStats();
                renderer.draw(frame,320,180);
                renderer.finishPreview();
                return renderer.stats(false).landscapeUpload;
            };
            pages[key]=original;
            render();
            pages.clear();
            render();
            pages[key]=original;
            if(render() || workStats.pageHits!=1) throw std::runtime_error("Lost retired terrain page");
            auto edit=std::make_shared<island::Patch>(*original);
            edit->mesh[30].colour.x*=.75f;
            pages[key]=edit;
            auto bytes=render();
            if(!bytes || !workStats.partialSaved) throw std::runtime_error("Missing partial ground update");
            std::cout<<"PATCH updated "<<bytes<<" skipped "<<workStats.partialSaved<<std::endl;
        }
        frame.marks=nullptr;
        frame.understory=nullptr;
        frame.scenery=nullptr;
        p.observing=false;
    }
    if(edges || mode=="survey") return 0;
    fx.particles.clear();
    auto grove=std::make_shared<std::vector<Tree>>();
    for(int i=0;i<4;++i) grove->push_back({{(i-1.5f)*7,0,-19},1,0,i});
    auto fixture=std::make_shared<Bindings>();
    auto art=std::make_shared<SessionAssets>(assets());
    art->regional=false;
    fixture->assets=art;
    BindingScope local(fixture);
    gpu::Renderer renderer(&device,{},grove);
    p.eye=1.68f; p.yaw=0; p.feet={}; p.pitch=.29f;
    for(int i=0;i<3;++i) {
        if(i==1) {p.feet={-10.5f,0,-14};p.pitch=.45f;}
        if(i==2) {p.feet={0,0,22};p.pitch=.15f;}
        renderer.draw(frame,1280,720);
        capture(renderer,std::to_string(i));
    }
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
