// The regression runner checks package isolation and mod behaviour here.
// Temporary manifests exercise the real registry, inventory and fallback geometry.
#include "../src/range/content.hpp"
#include "../src/creator/world_preview.hpp"
#include "../src/range/surface_data.hpp"
#include "../src/range/player_pose.hpp"
#include "../src/range/loose_view.hpp"
#include "../src/engine/persistence/state.hpp"
#include "../src/range/vehicle_view.hpp"
#include <chrono>
#include <iostream>

using namespace top::range;
using namespace top::content;
namespace model=top::model;
namespace {
template<class Fn> void rejects(Fn run) {
    try {run();} catch(const std::exception&) {return;}
    throw std::runtime_error("Invalid package accepted");
}
struct Workspace {
    fs::path path=fs::temp_directory_path()/("top-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Workspace() {fs::create_directory(path);}
    ~Workspace() {std::error_code ec; fs::remove_all(path,ec);}
};
}
int main() try {
    data::Library official;
    check(official.missions.size()==2 && official.diagnostic("")=="core.grid" && official.diagnostic("island")=="core.island","Stock mission count");
    check(official.missions.at("core.island").paths.waterMotion==WaterMotion::legacy,"Old water defaults changed");
    {
        Record lake{"mod.water",{},{}};
        for(auto [name,mode]:{std::pair{"legacy",WaterMotion::legacy},{"glass",WaterMotion::glass},
                {"calm",WaterMotion::calm},{"breeze",WaterMotion::breeze},{"moderate",WaterMotion::moderate},
                {"chop",WaterMotion::chop},{"weather",WaterMotion::weather}}) {
            lake.values["water_motion"]=name;
            check(data::waterMotion(lake)==mode,"Incorrect water motion");
        }
        lake.values["water_motion"]="stormy";
        rejects([&]{data::waterMotion(lake);});
    }
    {
        // Exercise a renamed project in a path outside the user's Mods folder.
        Workspace local;
        auto root=local.path/u8"L\u00e4hde \u5c71"/"Built";
        fs::create_directories(root/"Map");
        fs::create_directories(root/"View");
        fs::copy_file("assets/maps/meridia.map",root/"Map/test.map");
        std::ofstream(root/"Map/package.json")<<R"({"id":"hill","version":"1","requires":{"core":"1"},"definitions":{
            "survey":{"kind":"resource","path":"test.map"},
            "world":{"preset":"core.island_world","survey":"hill.survey","water_motion":"weather",
                     "wave_scale":1.5,"wave_height_m":0.1,"ripple_rate":0}}})";
        auto view=[&](const char* world,const char* slots) {
            std::ofstream(root/"View/package.json")<<R"({"id":"visit","version":"1","requires":{"core":"1","hill":"1"},
                "definitions":{"explore":{"preset":"core.island","network_slots":")"<<slots<<R"(","campaign_slots":false,
                "water_motion":"calm","spawn_x":-36,"spawn_z":85,"heading_rad":1.1,"world":")"<<world<<R"("}}})";
        };
        top::creator::WorldPreview request{root,"visit.explore"};
        view("hill.world","");
        auto index=request.open();
        data::Library preview(index->catalog,request.mission,true,false);
        auto& mission=preview.missions.at(request.mission);
        BindingScope selected(mission.resolve());
        check(assets().waterMotion==WaterMotion::calm && assets().waveScale==1.5f &&
              assets().waveHeight==.1f && !assets().ripple,"Creator changed the map or lost the mission water override");
        Scene scene(mission.layout);
        mission.prepare(scene);
        FreeCamera camera;
        request.position(camera,scene.world);
        Input input;
        const auto& pose=camera.advance(Player{},input,0);
        check(camera.active && pose.camera()==scene.world.start+Vec{0,80,0} && pose.yaw==1.1f &&
              pose.feet.x==-36 && pose.feet.z==85 && pose.gaze().y<-.8f,"Creator view lost selected spawn");
        view("core.island_world","");
        rejects([&]{request.open();});
        view("hill.world","1 2");
        rejects([&]{request.open();});
        view("hill.world","");
        std::ofstream(root/"other.json")<<"{}";
        rejects([&]{request.open();});
    }
    // Load the shipped manifest as an ordinary external mod, without baking a survey.
    {
        data::Library lib("assets/package.json","assets/maps/sandbox/package.json");
        {
            auto& north=lib.missions.at("sandbox.north");
            BindingScope binding(north.resolve());
            auto& model=assets().wearer;
            check(!model.sections.empty() && model.asset==assets().models.front().asset,"Shared wardrobe preview");
            Inventory kit;
            WardrobeCache cache;
            auto look=[&]{return cache.resolve(infantry::Kit::read(kit,Store::player),kit,Store::player);};
            auto original=look();
            check(original==model.defaults,"Preview disagrees with inventory");
            auto visible=[&](const model::Look& outfit,std::string name) {
                for(size_t i=0;i<model.sections.size();++i) if(model.asset->materials[i].name==name)
                    return model.sections[i].visible(outfit);
                throw std::runtime_error("Missing section "+name);
            };
            check(visible(original,"shorn") && !visible(original,"parted") && visible(original,"lauri"),"Helmet fit");
            for(auto slot:{Store::head,Store::trousers,Store::boots,Store::gloves}) {
                int id=kit.first(slot);
                check(id>=0 && !gearModel(kit.kind(id),kit,id).empty(),"Missing item mesh");
                check(kit.move({id,slot,Store::crate},true)==Result::ok,"Remove garment");
                auto bare=look();
                check(bare!=original && (slot!=Store::head || visible(bare,"parted")),"Coverage remained");
                check(kit.move({id,Store::crate,slot},true)==Result::ok && look()==original,"Restore garment");
            }
            for(int id=0;id<kit.count();++id) if(kit.info(id).socket==Store::facewear) {
                auto from=kit.where(id);
                check(kit.move({id,from,Store::facewear},true)==Result::ok,"Equip mask");
                auto masked=look();
                Bytes stream;
                StateArchive{stream,false}.field(kit);
                Inventory restored;
                StateArchive{stream,true}.field(restored);
                check(restored.first(Store::facewear)==id && restored==kit,"Restore worn mask");
                check(!visible(masked,"lauri") && !visible(masked,"moustache") &&
                      visible(masked,"lauri_eyes") && !visible(masked,"eero_eyes") && !visible(masked,"shorn") && visible(masked,"olive")!=visible(masked,"carbon"),"Mask concealment");
                check(kit.move({id,Store::facewear,from},true)==Result::ok && look()==original,"Remove mask");
            }
            int boots=kit.first(Store::boots);
            GroundAccess ground;
            ground.placement=Vec{0,0,1};
            check(kit.move({boots,Store::boots,Store::ground},false,ground)==Result::ok &&
                  visible(look(),"socks"),"Drop boot layer");
            ground.nearby.add(boots);
            check(kit.move({boots,Store::ground,Store::boots},false,ground)==Result::ok && look()==original,
                  "Pick up boots");
            auto gpu=std::make_unique<SurfaceData>();
            std::vector<SurfaceData::LitVertex> verts;
            std::vector<unsigned> indices;
            gpu->packProps(verts,indices);
            auto& shape=gpu->props.back();
            std::cout<<"Northern triangles";
            unsigned level=0;
            for(auto span:shape.levels) {
                unsigned count=0;
                gpu->drawLayers(span,model,model::dressed,[&](auto part){count+=part.count/3;},&original);
                constexpr unsigned budget[]{20000,9000,4000,3000,1500,2000};
                check(count>0 && count<=budget[level++],"Modular character triangle budget");
                std::cout<<" "<<count;
            }
            std::cout<<"\n";
        }
        {
            Workspace clothing;
            auto manifest=clothing.path/"package.json";
            auto publish=[&](std::string material) {
                std::ofstream(manifest)<<R"({"id":"addon","version":"1","requires":{"core":"1"},"definitions":{
                  "cap":{"preset":"core.north_helmet","worn_model":"core.woodland","worn_section":")"<<material<<R"("},
                  "gear":{"preset":"core.north_kit","item.helmet":"addon.cap"},
                  "mission":{"preset":"core.island","loadout":"addon.gear"}}})";
            };
            publish("helmet");
            data::Library mod("assets/package.json",clothing.path);
            auto& extra=mod.missions.at("addon.mission");
            check(extra.paths.wearer.sections.size()==mod.missions.at("core.island").paths.wearer.sections.size()+1,
                  "Independent wearable contaminated another mission");
            publish("missing");
            rejects([&]{data::Library invalid("assets/package.json",clothing.path);});
        }
        Workspace variant;
        auto file=variant.path/"package.json";
        auto overrideWorld=[&](const char* fields) {
            std::ofstream(file)<<R"({"id":"mod","version":"1","requires":{"sandbox":"1"},"definitions":{
              "map":{"preset":"sandbox.floor",)"<<fields<<R"(},"wind":{"preset":"sandbox.day","wind_x":4},"test":{"preset":"sandbox.test","world":"mod.map","environment":"mod.wind","exact_ammo":true}}})";
        };
        fs::copy_file("assets/maps/sandbox/deathmatch.js",variant.path/"deathmatch.js");
        fs::copy_file("assets/maps/sandbox/scale.gltf",variant.path/"scale.gltf");
        fs::copy_file("assets/maps/sandbox/package.json",variant.path/"base.json");
        auto overrideRig=[&](const char* fields) {
            std::ofstream(file)<<R"({"id":"mod","version":"1","requires":{"sandbox":"1"},"definitions":{
              "rig":{"preset":"sandbox.roles",)"<<fields<<R"(},
              "actor":{"preset":"sandbox.infantry","rig":"mod.rig"},
              "test":{"preset":"sandbox.test","character":"mod.actor"}}})";
        };
        overrideRig(R"("forearm_m":-1)");
        rejects([&]{data::Library invalid("assets/package.json",variant.path);});
        overrideRig(R"("eye_height_m":1.91)");
        rejects([&]{data::Library invalid("assets/package.json",variant.path);});
        overrideRig(R"("upper_arm_m":0.33,"forearm_m":0.25,"leg_m":0.42)");
        {
            data::Library profile("assets/package.json",variant.path,false);
            BindingScope scope(profile.missions.at("mod.test").resolve());
            auto& h=infantry::person();
            check(h.leg.upper==.42f && h.leg.lower==.42f && h.arm.upper==.33f && h.arm.lower==.25f,"Mod segment lengths");
            for(auto target:{Vec{},Vec{0,.03f,0},Vec{0,.46f,0},Vec{0,1,0}}) {
                auto arc=infantry::bendCircle({},target,{0,1,0},h.arm);
                check(std::abs(infantry::length(arc.joint())-.33f)<1e-5f &&
                      std::abs(infantry::length(arc.tip-arc.joint())-.25f)<1e-5f &&
                      std::abs(infantry::length(arc.tip)-std::clamp(target.y,.08f,.58f))<1e-5f,
                      "Unequal segments or unreachable endpoint");
            }
        }
        overrideWorld(R"("grid_major_m":0.5)");
        rejects([&]{data::Library invalid("assets/package.json",variant.path);});
        overrideWorld(R"("bank_x":499)");
        rejects([&]{data::Library invalid("assets/package.json",variant.path);});
        overrideWorld(R"("extent_m":100,"bank_height_m":2,"grid_minor_m":2)");
        data::Library mod("assets/package.json",variant.path);
        auto& altered=mod.missions.at("mod.test");
        auto& mission=lib.missions.at("sandbox.test");
        BindingScope pin(mission.resolve());
        check(assets().models.size()==2 && assets().models[1].at.x==-5 &&
              assets().models[0].asset==assets().wearer.asset && assets().models[0].motion.roles.size()>=7 &&
              mod.catalog.models.at("core.woodland").path==lib.catalog.models.at("core.woodland").path &&
              mod.catalog.models.at("sandbox.scale").path==lib.catalog.models.at("sandbox.scale").path,"Sandbox model parity");
        // Exercise the public mod path, including packaged gesture defaults.
        {
            bind::Profile map;
            map.load(lib.catalog);
            for(auto& row:map.rows) for(auto key:row.keys)check(!map.conflicts(row,key),"Default key conflict");
            std::vector<bind::Op> events;
            auto send=[&](bind::Op op,bool on){if(on)events.push_back(op);};
            auto key=[&](int vk,int t){map.event(vk,true,t,send);map.event(vk,false,t+30,send);};
            key(17,10);key(17,95);
            check(events==std::vector{bind::Op::ready},"Ctrl double tap");
            events.clear();
            map.event(17,true,250,send);key('F',260);map.event(17,false,310,send);key(17,350);
            check(events==std::vector{bind::Op::safety},"Modifier consumed");
            events.clear();
            key(2,500);map.event(2,true,700,send);map.poll(1300,send);map.event(2,false,1350,send);
            check(events==std::vector{bind::Op::aim,bind::Op::focus},"RMB click and hold");
            map.context=17;events.clear();key('X',1400);
            check(events==std::vector{bind::Op::release},"Release priority");
            Workspace local;
            auto path=(local.path/"bindings").string();
            map.rows.front().keys[1]={88,0,0};map.save(path);
            bind::Profile copy;copy.load(lib.catalog);copy.read(path);
            check(copy.rows.front().keys[1].vk==88,"Saved alternate");
            Inventory kit;
            check(kit.draw(true) && kit.info(kit.primary()).mechanism.sidearm && kit.draw(false),"Sidearm swap");
            struct Clear{bool obstructed(Vec,Vec,Vec,float)const{return false;}} clear;
            Player p;p.armed=true;
            Rifle gun;
            auto step=[&](unsigned keys=0,bool shoot=false,bool reload=false){
                Input in{keys};in.fire=shoot;in.reload=reload;return gun.tick(p,in,kit,clear);
            };
            check(!step(changeSafety,true) && kit.chamber(),"Safe");
            step(changeSafety|changeMode);
            for(int i=0;i<100;++i)step(triggerHeld);
            check(gun.shots==13,"Fractional cadence");
            for(auto& w:kit.weapons)if(kit.stowed(kit.where(w.id))){
                auto result=kit.move({w.id,kit.where(w.id),{Store::primary,Store::player}},false);
                check(result==Result::ok,"Swap loaded weapon");
                for(int i=0;i<120;++i)step();
                auto shot=step(0,true);
                check(shot.has_value() && shot->profile,"Live weapon");
                auto& m=kit.info(w.id).mechanism;
                auto q=kit.profile(shot->profile<<16);
                check(q && q->drag>0 && (m.feed!=Feed::tube || q->pellets==9),"Selected ammunition");
                if(m.manual){
                    check(!kit.chamber(),"Manual cycle delay");
                    for(int i=0;i<m.cycle;++i)step();
                    check(kit.chamber(),"Automatic follow up");
                    int count=kit.loaded();
                    step(0,false,true);
                    for(int i=0;i<m.insert;++i)step();
                    check(kit.loaded()==count+1,"Single round insert");
                    step(0,true);
                    check(!gun.loading,"Interrupt insert");
                }
            }
        }
        Scene scene(mission.layout);
        mission.prepare(scene);
        auto& w=scene.world;
        {
            check(!assets().exactAmmo && assets().wind.x==0,"Calm sandbox with approximate counts");
            BindingScope crosswind(altered.resolve());
            check(assets().exactAmmo && assets().wind.x==4,"Mission overrides");
            Inventory kit;
            auto profile=kit.chamber()>>16;
            auto& ammo=*Projectiles::definition(profile);
            PhysicalObject board;
            board.center={0,3,10};board.half={.2f,1,.03f};board.skin=Skin::wood;
            Queries query{w,scene.collision,{},ObjectView(&board,1)};
            Projectiles shots;
            shots.launch({0,3,12},{0,0,-ammo.speed},Ammo::ball,RoundSource::player,profile);
            int hits=0;
            auto tick=[&]{shots.tick(query,[&](Hit h,Vec,Vec,Vec){check(h.object==0,"Prop hit");++hits;},
                [](Vec,Vec,Vec,float){return false;});};
            tick();
            auto& shot=shots.rounds.front();
            check(hits==1 && shot.contacts==1 && shot.ticks && shot.position.z<9.97f &&
                infantry::length(shot.velocity)<ammo.speed,"Wood penetration and energy loss");
            tick();
            check(hits==1 && shot.velocity.y<0 && shot.velocity.x>0,"Drag, gravity, crosswind and no repeat hit");
            Hit steel;steel.surface=Surface::steel;steel.normal={0,1,0};
            check(Projectiles::continues(shot,ammo,query,steel,{},infantry::unit(shot.velocity)) &&
                shot.velocity.y>0 && !Projectiles::continues(shot,ammo,query,steel,{},infantry::unit(shot.velocity)),
                "Bounded steel ricochet");
            Bytes bytes;
            StateArchive{bytes,false}.field(shot);
            Round copy;StateArchive{bytes,true}.field(copy);
            check(copy==shot,"Save active projectile");
        }
        // The preview and every live subject share one set of mesh buffers.
        auto gpu=std::make_unique<SurfaceData>();
        std::vector<SurfaceData::LitVertex> vertices;
        std::vector<unsigned> indices;
        gpu->packProps(vertices,indices);
        auto& shape=gpu->props.back();
        check(shape.levels[0].first==gpu->props.front().levels[0].first,"Duplicate live geometry");
        auto triangles=[&](SurfaceData::Span level,unsigned layers){
            unsigned count=0;
            gpu->drawLayers(level,assets().wearer,layers,[&](auto section){count+=section.count/3;});
            return count;
        };
        auto full=triangles(shape.levels[0],model::dressed);
        check(full>0 && full<=10000 && triangles(shape.levels[0],model::dressed & ~model::vest)<full,"Wardrobe visibility");
        auto medium=triangles(shape.levels[1],model::dressed),far=triangles(shape.levels[2],model::dressed);
        check(full>medium && medium>far && far>0,"Character LOD reduction");
        // Stock art and its authored rest measurements must agree.
        auto& human=infantry::person();
        auto& nodes=assets().wearer.asset->nodes;
        auto joint=[&](std::string name) {
            auto it=std::find_if(nodes.begin(),nodes.end(),[&](auto& n){return n.name==name;});
            check(it!=nodes.end(),"Missing woodland joint");
            return model::point(it->world,{});
        };
        auto segment=[&](std::string a,std::string b,float expected){
            float measured=infantry::length(joint(a)-joint(b));
            check(std::abs(measured-expected)<.0001f,"Woodland rig measurement mismatch");
        };
        segment("armL","armR",human.shoulderHalf*2);
        segment("thighL","thighR",human.hipHalf*2);
        for(std::string side:{"L","R"}) {
            segment("thigh"+side,"shin"+side,human.leg.upper);
            segment("shin"+side,"boot"+side,human.leg.lower);
            segment("arm"+side,"elbow"+side,human.arm.upper);
            segment("elbow"+side,"hand"+side,human.arm.lower);
        }
        auto& gait=human.gait;
        check(gait.enabled && gait.sample(gait.cycle,gait.pace[0],0,0)==gait.cycle[0] &&
              std::abs(gait.sample(gait.cycle,gait.pace[2],1,1)-gait.cycle[4])<1e-5f,"Gait profile");
        // Exercise package-defined controls on a real Sandbox world, without a window.
        {
            Player p;
            p.feet=w.start;
            p.armed=true;
            for(int i=0;i<35;++i) check(w.tick(p,{forward|walkPace}),"Walk command");
            check(std::abs(p.velocity.z+gait.pace[0])<.001f && std::abs(p.feet.x-w.start.x)<.0001f,"Walk pace or drift");
            check(p.stepCycle>0 && p.renderEye()!=p.camera(),"Presentation motion");
            // Two complete flat strides. Both thighs must remain attached
            // to one pelvis. Check world-space slip during each support phase.
            check(!assets().skeleton.fingers.empty(),"Missing grip chains");
            auto walker=p;
            float slip=0,separation=0;
            auto previous=infantry::worldPose(walker,w);
            for(int tick=0;tick<170;++tick){
                float phase=walker.stride;
                check(w.tick(walker,{forward|walkPace}),"Walk cycle");
                auto pose=infantry::worldPose(walker,w);
                for(int i:{0,1}){
                    auto hip=pose.pelvis.point({(i?1.f:-1.f)*human.hipHalf,0,0});
                    separation=std::max(separation,infantry::length(hip-pose.thigh[i].o));
                    auto planted=[&](float t){return (i?1:-1)*std::cos(2*infantry::pi*t)>0;};
                    if(planted(phase) && planted(walker.stride))
                        slip=std::max(slip,infantry::length(pose.boot[i].o-previous.boot[i].o));
                }
                previous=pose;
            }
            std::cout<<"Walk hip separation "<<separation<<" support slip "<<slip<<std::endl;
            check(separation<.001f && slip<.001f,"Detached hip or sliding boot");
            p.aim=1;
            check(p.renderEye()==p.camera(),"Sight stabilisation");
            for(int i=0;i<35;++i) w.tick(p,{back});
            check(std::abs(p.velocity.z-gait.pace[1]*gait.reverse)<.001f,"Reverse pace");
            for(int i=0;i<35;++i) w.tick(p,{});
            float phase=p.stride;
            Input turn;turn.mx=450;
            w.tick(p,turn);
            check(p.turnLag>0 && p.turnLag<=gait.turnLimit && p.stride==phase,"Turn without travel");
            for(int i=0;i<35;++i) w.tick(p,{});
            check(!p.turnLag && p.stride==phase,"Stationary feet");
            struct Clear {bool obstructed(Vec,Vec,Vec,float) const {return false;}} clear;
            Rifle gun;
            Inventory kit;
            Input ready{toggleReady};ready.fire=true;
            check(!gun.tick(p,ready,kit,clear) && p.lowReady && p.lowered>0,"Low ready blocks fire");
            ready.consumeEdges();
            check(!ready.keys,"Readiness edge was repeated");
            ready.observing=true;
            for(int i=0;i<35;++i) gun.tick(p,ready,kit,clear);
            check(p.lowReady && !p.lowered && p.aim==1,"Temporary shoulder");
            gun.tick(p,{},kit,clear);
            check(p.lowered>0,"Restore low ready");
            gun.tick(p,{toggleReady},kit,clear);
            check(!p.lowReady,"Manual raise");
            auto parts=kit.fittings();
            parts.fit.support.z=.39f;parts.grip=false;
            auto hands=infantry::handling(p,0,parts);
            check(hands.left.o==hands.rifle.point(parts.fit.support),"Author grip");
            // Empty reload, interruption after insertion, chamber-only resume.
            check(parts.fit.chamber>0,"Missing chamber marker");
            while(kit.chamber()) kit.cycle();
            Input reload;reload.reload=true;
            gun.tick(p,reload,kit,clear);
            for(int i=0;i<600 && !gun.insertions;i++) gun.tick(p,{},kit,clear);
            check(gun.insertions==1 && kit.loaded()>0 && !kit.chamber(),"Premature chamber");
            int mag=kit.seated(),rounds=kit.loaded();
            p.armed=false;
            gun.tick(p,{},kit,clear);
            check(!gun.loading && !kit.chamber() && kit.seated()==mag,"Interrupted reload");
            p.armed=true;
            gun.tick(p,reload,kit,clear);
            for(int i=0;i<600 && gun.loading;i++) gun.tick(p,{},kit,clear);
            check(kit.chamber() && kit.loaded()==rounds-1 && kit.seated()==mag && gun.insertions==1,"Chamber resume");
            check(gait.skinRate(0)==60 && gait.skinRate(900)==30 &&
                  gait.skinRate(8100)==15 && gait.skinRate(40000)==8,"Skin update bands");
        }
        std::cout<<"Woodland triangles";
        for(auto level:shape.levels) if(level.count) std::cout<<" "<<triangles(level,model::dressed);
        std::cout<<"\n";
        std::vector<Dressed> people(264);
        CharacterMotion actor;
        for(size_t i=0;i<people.size();++i) {
            actor.feet={float(i),0,8};
            actor.eye=i%3==0?.42f:i%3==1?1.05f:1.68f;
            actor.velocity={0,0,3.6f};
            actor.stride=float(i%10)*.1f;
            people[i]={infantry::worldPose(actor,w,i%2?.5f:0.f),model::dressed,0,{},{}};
            auto& pose=people[i].joints;
            for(int side:{0,1}) {
                auto distance=[](auto a,auto b){return infantry::length(a.o-b.o);};
                check(std::abs(distance(pose.thigh[side],pose.shin[side])-human.leg.upper)<.0001f &&
                      std::abs(distance(pose.shin[side],pose.boot[side])-human.leg.lower)<.0001f &&
                      std::abs(distance(pose.sleeve[side],pose.forearm[side])-human.arm.upper)<.0001f,
                      "Live limb length changed");
            }
        }
        unsigned uploads=0;
        auto upload=[&](unsigned,unsigned width,unsigned height,const model::Rows* rows){
            check(width==3*assets().skeleton.joints.size() && height<=64 && rows,"Palette bounds");
            ++uploads;
        };
        gpu->animate(std::span(people).first(132),upload);
        check(uploads==3,"Standard crowd");
        uploads=0;
        gpu->animate(people,upload);
        check(uploads==3,"Large crowd growth");
        uploads=0;
        gpu->animate(people,upload);
        check(!uploads && !gpu->skinChanged,"Repeated crowd upload");
        people[0].layers^=model::helmet;
        gpu->animate(people,upload);
        check(!uploads && gpu->skinChanged,"Wardrobe invalidation");
        people.back().joints.head.o.x+=.1f;
        gpu->animate(people,upload);
        check(uploads==1,"Unrelated palettes uploaded");
        uploads=0;
        auto& distant=people.back();
        distant.sample={1,1,1,10,8};
        gpu->animate(people,upload);
        distant.joints.head.o.x+=.01f;
        gpu->animate(people,upload);
        check(!uploads,"Distant palette within period");
        distant.sample.period++;
        gpu->animate(people,upload);
        check(uploads==1,"Missed distant palette");
        distant.sample.generation++;
        distant.joints.head.o.x+=.01f;
        gpu->animate(people,upload);
        check(uploads==2,"Stale palette after handover");
        check(mission.noclip && !w.vehicles && !w.rangeActors && !w.forest && !mission.script &&
              w.daylight.sample(100000)==12 && w.clear(w.start,1.8f),"Sandbox setup");
        check(w.clear({499,0,499},1.8f) && !w.clear({501,0,0},1.8f) && scene.mesh.size()<1000,
              "Sandbox bounds or unexpected floor tessellation");
        check(!w.clear({-9,0,-6},1.8f) && !w.clear({-5,0,3},1.8f),"Solid fixtures");
        auto walk=[&](float x,float dest,float expected) {
            CharacterMotion p;
            p.feet={x,0,6};
            for(int i=0;i<1000 && p.feet.z>dest;++i) check(w.tick(p,{forward}),"Movement");
            check(p.feet.z<=dest && std::abs(p.feet.y-expected)<.03f,"Sandbox traversal");
        };
        walk(4,-1,1.44f);
        walk(12,-4,1.5f);
        walk(12,-13,0);
        {
            BindingScope other(altered.resolve());
            Scene server(altered.layout,false);
            altered.prepare(server);
            check(server.mesh.empty() && server.world.terrain.limit==100 &&
                  server.world.terrain.ground(12,-4)==2 && w.terrain.ground(12,-4)==1.5f,
                  "Independent headless mod terrain");
        }
        for(float z=-13;z<=5;z+=.25f) {
            float y=w.terrain.ground(12,z);
            check(std::abs(scene.collision.trace({12,4,z},{0,-1,0},6)-(4-y))<.001f,"Ramp trace mismatch");
        }
    }
    auto& grid=official.missions.at("core.grid");
    grid.install();
    for(size_t i=0;i<itemDefaults().size();++i) {
        auto& a=itemDefaults()[i]; auto& b=fixtureItems[i];
        check(a.name==std::string(b.name) && a.grams==b.grams && a.volume==b.volume &&
              a.litres10==b.litres10 && a.fetchTicks==b.fetchTicks,"Stock item mismatch");
    }
    check(Rifle{}.reloadTime==150 && Rifle{}.removeAt==111 && Rifle{}.insertAt==39,"Stock weapon timing");
    auto& heli=official.assemblies.at("core.helicopter");
    Bench a(heli),b(heli);
    for(int i=0;i<60;++i) a.step(heli,.5,1);
    auto state=[&](std::string key){return a.states.at(heli.indices.at(key));};
    check(state("main").rpm==3500./16 && state("tank").litres<74 && state("engine").temperature>15 &&
          b.states.at(heli.indices.at("tank")).litres==74,"Power flow or state isolation");
    auto rec=official.catalog.records.at("core.helicopter");
    rec.values["part.gearbox.input"]="main";
    rejects([&]{ Assembly::compile(rec); });
    rec.values["part.gearbox.input"]="tank";
    rejects([&]{ Assembly::compile(rec); });
    rec.values["part.gearbox.input"]="missing";
    rejects([&]{ Assembly::compile(rec); });
    Workspace temp;
    // A total conversion may have a different namespace and no base manifest.
    auto folder=temp.path/"standalone"/"replacement";
    fs::create_directories(folder);
    fs::copy("assets",folder,fs::copy_options::recursive);
    for(auto& file:fs::recursive_directory_iterator(folder)){
        if(file.path().filename()!="package.json") continue;
        std::ifstream input(file.path());
        std::string text{std::istreambuf_iterator<char>(input),{}};
        input.close();
        for(size_t i=0;(i=text.find("\"core",i))!=text.npos;i+=6) text.replace(i,5,"\"north");
        std::ofstream(file.path())<<text;
    }
    std::ofstream(folder.parent_path()/"plain.map")<<"World 2\nhalf_extent 2048\nsector plain\nfocus 0 0\nheight_grid 2\n1 5\n1 5\n"
        "soil_column A snow 0.12 dirt 0.3 0.2\nsoil_column B rock 0 rock 0 0\nsoil_grid 2\nAB\nBA\n"
        "landscape 32 8 12 600\ncover 3 23 52 12 2 0\ntown Grove -1024 0\n"
        "district Grove residential 140 40 3\nflight over_grove -1200 0 -850 0 55 100\n";
    // Only the test creates these worlds. A second mod derives through the
    // first without restating the original dependency or its asset paths.
    std::ofstream(folder.parent_path()/"fixture.json")<<R"({
      "id":"fixture","version":"1","requires":{"north":"1"},"definitions":{
        "heights":{"kind":"resource","path":"plain.map"},
        "plain":{"preset":"north.island_world","survey":"fixture.heights","view_m":0},
        "flight":{"preset":"north.island","world":"fixture.plain","spawn_x":1024},
        "flat":{"kind":"world","layout":"flat","seed":417,"terrain":"north.atlas",
                "surfaces":"north.surfaces","vehicle":"north.six_wheel",
                "vehicle_x":2,"vehicle_z":19,"object.case":"north.load0"},
        "workshop":{"preset":"north.grid","world":"fixture.flat","actors":false,"casualty":false},
        "training":{"preset":"north.grid","loadout":"north.variant_kit"}}})";
    std::ofstream(folder.parent_path()/"third.json")<<R"({
      "id":"third","version":"1","requires":{"fixture":"1"},"definitions":{
        "session":{"preset":"fixture.workshop","hour":8}}})";
    data::Library alternate(temp.path/"absent.json",folder.parent_path());
    check(!alternate.catalog.packages.contains("core"),"Base package was still loaded");
    check(alternate.diagnostic("")=="north.grid" && alternate.diagnostic("island")=="north.island","Namespace-specific shortcut");
    auto& flight=alternate.missions.at("fixture.flight");
    flight.install();
    {
        auto plain=std::make_unique<Scene>(flight.layout,false);
        flight.prepare(*plain);
        const auto& preset=island::activeMap();
        check(preset.plan.flights.size()==1 && preset.plan.cover[3].material==23 &&
              !preset.landmarks.cells.empty(),"Mod survey population");
        bool house=false;
        preset.landmarks.visit(-1200,-160,-860,160,[&](const Landmark& item){
            house|=item.form==Form::house;
        });
        check(house,"Mod district not built");
        Soil ground;
        ground.area=plain->world.soilArea;
        check(!ground.area.columns && ground.area.enabled(),"Plain survey has no fine strip");
        check(ground.area.material(-512,-512)==SurfaceType::snow &&
              ground.area.material(512,-512)==SurfaceType::rock,"Mod column lookup");
        auto bad=temp.path/"bad.map";
        for(auto fragment:{"soil_column A mist 1 rock 0 0","soil_column A dirt 1 rock 0 1.1",
                           "soil_grid 2049\nAA","soil_grid 2\nAA\nAA",
                           "soil_column A rock 0 rock 0 0\nsoil_grid 2\nAA\nA"})
            rejects([&]{
                std::ofstream(bad)<<"World 2\nhalf_extent 2048\nfocus 0 0\n"<<fragment<<"\n";
                island::Plan rejected(bad.string());
            });
        check(!plain->world.forest && !assets().landscapeRange && plain->world.start.y==1 &&
              !plain->world.terrain.contains(2100,0),"Mod grid height, extent or settings");
    }
    auto& workshop=alternate.missions.at("third.session");
    workshop.install();
    auto flat=std::make_unique<Scene>(workshop.layout,false);
    workshop.prepare(*flat);
    check(flat->world.vehicles && flat->world.initialVehicle.spec().count==6 &&
          flat->world.initial.size()==1 && !flat->world.rangeActors,"Standalone workshop");
    auto truckCopy=flat->world.initialVehicle;
    check(truckCopy.body.pose.o.x==2 && truckCopy.body.pose.o.z==19,"Package vehicle spawn");
    truckCopy.chargeAh=0;
    truckCopy.startEngine();
    check(!truckCopy.running,"Empty battery started engine");
    truckCopy.chargeAh=2;
    truckCopy.startEngine();
    check(truckCopy.running && truckCopy.chargeAh<2 && !flat->world.initialVehicle.running,"Starter isolation");
    auto& dusk=alternate.missions.at("fixture.training");
    dusk.install();
    Inventory mixed(true);
    int worn=mixed.first(Store::head),spare=mixed.count()-1;
    int guard=mixed.first({Store::head,RangeStock::host(1)});
    check(mixed.record(worn)->key=="north.helmet" && mixed.record(spare)->key=="north.light_helmet" &&
          mixed.definition(guard)==mixed.definition(spare) && mixed.grams(spare)==980 &&
          mixed.grams(worn)==1340 && mixed.kind(worn)==mixed.kind(guard),"Multiple definitions for one role");
    check(mixed.move({worn,Store::head,Store::crate},true)==Result::ok &&
          mixed.move({spare,Store::crate,Store::head},true)==Result::ok &&
          mixed.record(mixed.first(Store::head))->key=="north.light_helmet","Variant transfer");
    auto training=std::make_unique<Scene>(dusk.layout,false);
    dusk.prepare(*training);
    check(training->world.initial.size()==9 && training->world.initial[5].support==4 &&
          training->world.timeline && training->world.timeline->front().tick==0,"Object placement and timeline");
    fs::remove(folder/"terrain.rgb");
    rejects([&]{data::Library missing(folder/"package.json");});
    data::Library headless(folder/"package.json",{},false);
    check(headless.missions.at("north.grid").stock->entries.size()==25,"Headless package");
    grid.install();
    check(mixed.record(spare)->key=="north.light_helmet","Session lost its definitions");
    auto mods=temp.path/"Mods";
    fs::create_directories(mods/"north");
    auto mod=mods/"north/package.json";
    std::ofstream(mod)<<R"({
      "id":"north","version":"1","requires":{"core":"1"},
      "definitions":{
        "helmet":{"preset":"core.helmet","name":"Patrol helmet","grams":1250},
        "round":{"preset":"core.ball","speed_mps":530,"grams":14},
        "carbine":{"preset":"core.rifle","interval_ticks":15,"ball":"north.round",
                   "support_z":0.385,"sight_y":0.03,"muzzle_m":0.63,"remove_remaining_pct":68},
        "marker":{"preset":"core.tracer","grams":17,"speed_mps":305,"name":"Marker"},
        "drum":{"preset":"core.mag","rounds":90},
        "kit":{"preset":"core.kit","item.helmet":"north.helmet","item.rifle":"north.carbine",
               "item.mag":"north.drum","feed.0":"ball north.marker"},

        "truck":{"preset":"core.carrier","model":"","part.engine.max_rpm":5100,"part.tank.litres":99,
                 "lamp_power":123,"lamp_inner_deg":12,"lamp_outer_deg":30,
                 "part.gearbox.ratio":9,"part.wheel0.z":2.37,"part.drive.brake_nm":9990,"part.gearbox.forward":"4 2 1",
                 "part.wheel0.drive_weight":0,"part.wheel2.steer_rad":0.1,"part.upper.angle_rad":2,"part.seat0.x":0.39},
        "forest":{"preset":"core.spruce","density":0.32,
                  "broadleaf_calendar":"summer summer autumn autumn bare bare bare bare bare summer summer summer"},
        "sky":{"preset":"core.winter","calendar_year":2028,"calendar_month":3,"calendar_day":4},
        "world":{"preset":"core.island_world","vehicle":"north.truck","forest":"north.forest","seed":15},
        "demo":{"preset":"core.island","loadout":"north.kit","world":"north.world","hour":7,
                "environment":"north.sky","provider.weather":"disabled"},
        "yard":{"preset":"core.grid_world","part.wall.type":"box","part.wall.x":10,"part.wall.y":2,
                "part.wall.z":20,"part.wall.hx":1,"part.wall.hy":2,"part.wall.hz":3,"part.wall.colour":675000},
        "practice":{"preset":"core.grid","world":"north.yard"}
      }})";
    {
        auto base=temp.path/"bundled-install";
        fs::copy("assets",base,fs::copy_options::recursive);
        auto bundled=base/"Packages"/"north";
        fs::create_directories(bundled);
        fs::copy_file(mod,bundled/"package.json");
        data::Library stock(base/"package.json");
        check(stock.missions.at("north.demo").paths.broadleaf==Broadleaf::autumn,"Bundled mission leaf phase");
        std::ofstream(bundled/"package.json")<<R"({"id":"north","version":"2","requires":{"core":"1"},
            "definitions":{"release":{"preset":"core.grid"}}})";
        data::Library upgraded(base/"package.json",mods,false);
        check(upgraded.missions.contains("north.release") && !upgraded.missions.contains("north.demo"),
              "Old preview displaced bundled release");
    }
    data::Library loaded("assets/package.json",mods);
    auto& demo=loaded.missions.at("north.demo");
    demo.install();
    {
        check(assets().broadleaf==Broadleaf::autumn && !demo.climate.clock.year,
              "Disabling weather lost the mission date for modded foliage");
        auto forest=loaded.catalog.records.at("north.forest");
        check(data::broadleafAtStart(forest,0)==Broadleaf::bare && data::broadleafAtStart(forest,12)==Broadleaf::summer,
              "Missing date or December leaf phase");
        forest.values["broadleaf"]="bare";
        check(data::broadleafAtStart(forest,3)==Broadleaf::bare,"Fixed leaf phase must override calendar");
        auto& phases=forest.values.at("broadleaf_calendar");
        phases+=" extra";
        rejects([&]{data::broadleafAtStart(forest,3);});
        phases="bare summer";
        rejects([&]{data::broadleafAtStart(forest,3);});
        phases="bare bare bare bare bare bare bare bare bare bare bare bad";
        rejects([&]{data::broadleafAtStart(forest,3);});
    }
    Truck truck(VehicleType::btr80,{});
    check(truck.fuel==99 && truck.spec().maxRpm==5100 && truck.spec().finalDrive==9 &&
          truck.spec().mounts[0].z==2.37f && truck.spec().brake==9990 && truck.spec().seats[0].x==.39f && truck.spec().hinges[0].angle==2 && assets().vehicle.empty(),"Vehicle");
    check(truck.spec().lampPower==123 && std::abs(truck.spec().lampOuter-.8660254f)<.00001f &&
          truck.spec().lampInner>truck.spec().lampOuter,"Package beam profile");
    check(truck.spec().gears.size()==3 && truck.spec().steering[2]==.1f &&
          truck.spec().driveWeights[0]==0 && truck.spec().driveWeights[1]>.32f,"Drive overrides");
    Inventory custom;
    auto fitting=custom.fittings();
    check(fitting.fit.support.z==.385f && fitting.fit.barrel==.63f && fitting.fit.remove==68,"Mod anchors");
    Player sighted;
    sighted.aim=1;
    auto aligned=infantry::handling(sighted,0,fitting);
    check(std::abs(aligned.rifle.point({0,.03f,.4f}).y)<.0001f,"Mod sight alignment");
    auto marker=custom.profile(custom.chamber());
    check(custom.loaded()==89 && marker && marker->key=="north.marker" && marker->speed==305 &&
          marker->grams==17 && marker->appearance==Ammo::tracer && custom.nextRound(0)==Ammo::ball,
          "Custom magazine or cartridge lost at chambering");
    check(custom.grams(0)==custom.info(0).grams+45*14+44*17,"Loaded magazine mass");
    UtilityModel fallback(truck.type);
    std::vector<infantry::BodyVertex> output;
    fallback.append(output,truck,false);
    check(!output.empty() && !fallback.seat.empty() && !fallback.panels[0].empty(),"Missing fallback parts");
    check(demo.hour==7 && assets().seed==15 && assets().density==.32f,"World");
    check(itemDefaults()[int(Item::helmet)].grams==1250 && std::string(itemDefaults()[int(Item::helmet)].name)=="Patrol helmet" &&
          itemDefaults()[int(Item::rifle)].speed[1]==530 && itemDefaults()[int(Item::rifle)].mass[1]==14 && Rifle{}.interval==15,"Kit");
    loaded.missions.at("north.practice").install();
    auto yard=std::make_unique<Scene>(grid.layout,false);
    grid.install();
    auto normal=std::make_unique<Scene>(grid.layout,false);
    check(yard->world.solids.size()==normal->world.solids.size()+1,"World placement");
    // Install the very same content in either discovery root.
    auto base=temp.path/"standalone-install";
    fs::create_directory(base);
    fs::copy_file(mod,base/"content.json");
    for(auto& root:{base,mods}) {
        auto start=std::chrono::steady_clock::now();
        data::Library library("assets/package.json",root);
        auto warm=std::chrono::steady_clock::now();
        for(int i=0;i<10000;++i) {
            auto& m=library.missions.at("north.demo");
            if(m.names!=demo.names || m.chassis.torque!=demo.chassis.torque || m.paths.seed!=demo.paths.seed)
                throw std::runtime_error("Source-dependent data");
        }
        using Ms=std::chrono::duration<double,std::milli>;
        std::cout<<root.filename()<<" load_ms="<<Ms(warm-start).count()
                 <<" cached_10000_checks_ms="<<Ms(std::chrono::steady_clock::now()-warm).count()<<'\n';
    }
    auto bad=mods/"bad.json";
    for(auto text:{
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "team":{"preset":"core.team","member.01.id":1},
             "demo":{"preset":"core.grid","roster":"b.team"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "team":{"preset":"core.team","member.01.behaviour":"unknown"},
             "demo":{"preset":"core.grid","roster":"b.team"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "test":{"preset":"core.grid","at.20":"infantry on infantry off"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "bad":{"preset":"core.utility","lamp_inner_deg":25,"lamp_outer_deg":25}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "bad":{"preset":"core.utility","part.gearbox.forward":"1 2 3"}}})",
        R"({"id":"b","version":"1","definitions":{"bad":{"kind":"structure","place.0":"box 1 2"}}})",
        R"({"id":"north","version":"1","definitions":{"a":{"kind":"assembly"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "kit":{"preset":"core.kit","stock.017":"rifle primary 000"},
             "demo":{"preset":"core.grid","loadout":"b.kit"}}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{
             "kit":{"preset":"core.kit","stock.999":"helmet head player"},
             "demo":{"preset":"core.grid","loadout":"b.kit"}}})",
        R"({"id":"b","version":"1","requires":{"core":"2"},"definitions":{"a":{"kind":"assembly"}}})",
        R"({"id":"b","version":"1","definitions":{"a":{"preset":"b.a"}}})",
        R"({"id":"b","version":"1","definitions":{"a":{"preset":"core.helmet"}}})",
        R"({"id":"b","id":"other","version":"1","definitions":{}})",
        R"({"id":"b","version":"1","requires":{"core":"1"},"definitions":{"a":{"preset":"core.grid","hour":30}}})"}) {
        std::ofstream(bad)<<text;
        rejects([&]{data::Library broken("assets/package.json",mods);});
    }
    data::Library filtered("assets/package.json",mods,true,{"bad.json"});
    check(filtered.missions.contains("north.demo"),"Disabled package was still loaded");
    std::cout<<"PASS packages, stock data, mod mission, assembly, isolation and validation\n";
}
catch(const std::exception& e) { std::cerr<<"Content regression: "<<e.what()<<std::endl; return 1; }
