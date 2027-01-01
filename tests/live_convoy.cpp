// Run from the staged game folder. Exercise the packaged map, controllers,
// live contact stream and loop without requiring a graphics device.
#include "../src/range/benchmark.hpp"
#include "../src/game/ui/menu_scene.hpp"
#include <iostream>
using namespace top::range;
int main() try {
    data::Library library("assets/package.json","Mods");
    backdrop::Scene scene({library,"bothnia.convoy"});
    BindingScope scope(scene.pin);
    auto check=[](bool value,const char* why){if(!value) throw std::runtime_error(why);};
    check(scene.landscape && !library.missions.contains(scene.spec.id),"Expected a streamed local mission");
    auto& s=*scene.state;
    check(s.vehicles.size()==2 && !s.actors.active && s.actors.size()==0,"Expected two uncrewed vehicles");
    auto dusk=scene.frame(0).lighting;
    float fraction=.5f-.5f*infantry::dot(dusk.moon.direction,dusk.moon.toSun);
    check(dusk.sunlight().y<0 && dusk.lunarShadows() && fraction>.6f && fraction<.9f,
          "Expected the convoy under a partial moon");
    Mixer mixer;
    Mixer::Block audio{};
    unsigned reports=0;
    float previous[2]{},initial[2]{};
    auto begin=ProfileClock::now();
    for(int i=0;i<int(scene.spec.duration*100);++i) {
        float t=i*.01f;
        scene.advance(t);
        scene.events.play(mixer,scene.view,t,true);
        mixer.mix(scene.view,audio);
        if(i%100) continue;
        std::cout<<t<<" s, hits "<<s.contacts.total();
        for(int j=0;j<2;++j) {
            const auto& v=s.vehicles.at(j);
            auto p=v.body.pose.o;
            std::cout<<" | "<<p.x<<","<<p.y<<","<<p.z;
            if(!i) {
                initial[j]=p.z;
                check(infantry::dot(v.body.pose.z,p-scene.view.camera())>0,"Camera must face the rear");
            } else check(p.z<=previous[j]+.1f,"Vehicle reversed");
            previous[j]=p.z;
        }
        std::cout<<std::endl;
    }
    std::cout<<"Live ticks and audio ms "<<millisecondsSince(begin)<<std::endl;
    for(auto& sound:scene.events.sounds) reports+=sound.cue==Cue::machineGun;
    check(reports==28 && s.contacts.total() && !mixer.droppedVoices(),"Burst count, contacts or voice budget");
    for(int j=0;j<2;++j) check(previous[j]<initial[j]-5,"Stationary carrier");
    scene.advance(0);
    check(!scene.state->contacts.total() && !scene.events.fired,"Loop retained state");
    std::cout<<"PASS live convoy\n";
    // Keep the driver arbitration test separate from the published scene.
    auto record=library.catalog.lookup(scene.spec.id,"mission");
    record.values["actors"]="true";
    auto mission=std::make_shared<data::Mission>(library.catalog,record,data::InventoryCompiler(library.catalog,true),true);
    mission->lock=scene.spec.mission->lock;
    mission->script=std::make_shared<MissionProgram>(MissionProgram{"drivers",R"(
        mission.onStart(()=>{
            mission.camera(0,2,-155,0,0);
            mission.seat(1,0,0); mission.seat(2,1,0);
            mission.vehicleRoute(1,[[0,-195]],3);
            mission.vehicleRoute(2,[[0,-182]],3,1,3);
        });
    )",{}});
    auto definition=scene.spec;
    definition.mission=mission;
    // The uncrewed scene has no actor assignments. Use the replacement
    // mission's compiled perception plan when its drivers start ticking.
    definition.art.perception=mission->paths.perception;
    backdrop::Scene crew(std::move(definition));
    BindingScope crewScope(crew.pin);
    auto& live=*crew.state;
    std::vector<infantry::MotionOrder> orders{{live.actors.handle(1),{}}};
    orders[0].intent.drive.brake=1;
    driveRoutes(live.script,live.actors,live.vehicles,crew.stage->collision,live.objects,nullptr,orders);
    check(orders.size()==2 && orders[0].intent.drive.brake==1,"Controller override");
    Player pedestrian;
    pedestrian.feet=live.vehicles.truck.body.pose.o+Vec{0,-1,-5};
    orders.clear();
    driveRoutes(live.script,live.actors,live.vehicles,crew.stage->collision,live.objects,&pedestrian,orders);
    check(orders.front().intent.drive.brake==1,"Obstacle braking");
    crew.advance(2);
    check(live.vehicles.truck.body.pose.o.z<initial[0]-.2f,"AI lead stationary");
    std::cout<<"PASS scripted crew and braking\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
