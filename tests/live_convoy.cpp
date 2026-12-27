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
    check(s.vehicles.size()==3 && s.actors.size()==12,"Convoy roster");
    auto initial=s.actors.motion(s.actors.get(10).host).feet;
    float front[3]{},stop[3]{};
    std::vector<infantry::MotionOrder> orders{{s.actors.handle(1),{}}};
    orders[0].intent.drive.brake=1;
    driveRoutes(s.script,s.actors,s.vehicles,scene.stage->collision,s.objects,nullptr,orders);
    check(orders.size()==3 && orders[0].intent.drive.brake==1,"Controller override");
    Player pedestrian;
    pedestrian.feet=s.vehicles.truck.body.pose.o+Vec{0,-1,5};
    orders.clear();
    driveRoutes(s.script,s.actors,s.vehicles,scene.stage->collision,s.objects,&pedestrian,orders);
    check(orders.front().intent.drive.brake==1,"Obstacle braking");
    auto begin=ProfileClock::now();
    for(int i=0;i<=21;++i) {
        scene.advance(float(i));
        if(i==2) check(infantry::length(initial-s.actors.motion(s.actors.get(10).host).feet)>1,"Patrol stationary");
        std::cout<<i<<" s, hits "<<s.contacts.total()<<" patrol "<<s.actors.motion(s.actors.get(10).host).feet.z;
        for(int j=0;j<3;++j) {
            auto& v=s.vehicles.at(j);
            auto p=v.body.pose.o;
            std::cout<<" | "<<p.x<<","<<p.y<<","<<p.z<<" rpm "<<v.rpm;
            if(i==0) front[j]=p.z;
            if(i==10) stop[j]=p.z;
        }
        std::cout<<std::endl;
    }
    std::cout<<"2100 live ticks ms "<<millisecondsSince(begin)<<std::endl;
    check(scene.events.fired==11 && s.contacts.total(),"Live shots");
    for(int j=0;j<3;++j) {
        auto& v=s.vehicles.at(j);
        check(v.driving.owner==s.actors.get(1+j*3).host && v.occupants[2],"Lost crew");
        check(stop[j]>front[j]+2 && v.body.pose.o.z<stop[j]-2,"Approach or withdrawal failed");
    }
    scene.advance(0);
    check(!scene.state->contacts.total() && !scene.events.fired,"Loop retained state");
    std::cout<<"PASS live convoy\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
