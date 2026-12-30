// Run the installed mission vehicle over its real contact bed. This offline
// diagnostic uses the same drivetrain and commits soil edits after every tick.
#include "../../src/range/content.hpp"
#include <iostream>
using namespace top::range;

int main(int argc,char** argv) {
    if(argc!=3) return 2;
    data::Library library("assets/package.json",argv[1],false);
    auto& mission=library.missions.at(argv[2]);
    mission.install();
    Scene scene(mission.layout,false);
    mission.deformable=true; // This probe explicitly exercises physical ground.
    mission.prepare(scene);
    auto& w=scene.world;
    Soil soil;
    soil.start(w.soilArea);
    w.terrain.soil=&soil;
    VehiclePhysics v;
    v.enabled=true;
    auto& t=v.truck;
    t=w.initialVehicle;
    int first=0,contacts=0;
    bool reversed=false;
    float peak=0,forward=0;
    auto start=t.body.pose.o;
    for(int i=0;i<1500;++i) {
        DriveInput d{};
        if(!i) d.ignition=d.parking=true;
        if(i<200) d.reverse=true;
        else d.throttle=1;
        v.step(w,d,{});
        soil.commit();
        forward=infantry::dot(t.body.velocity,t.body.pose.z);
        if(i<200 && t.direction<0 && forward<-.1f) reversed=true;
        if(i>=200 && !first && t.direction==1) first=i;
        for(auto& wheel:t.wheels) if(wheel.contact) {
            auto p=wheel.pose.o;
            // Vertical clearance is a proxy. A tilted tyre or contact with
            // scenery can also produce a non-zero reading.
            peak=std::max(peak,p.y-t.spec().radius-w.terrain.ground(p.x,p.z));
            ++contacts;
        }
    }
    std::cout<<"Spawn "<<start.x<<" "<<start.z<<" reversed "<<reversed
             <<" forward delay ticks "<<(first?first-200:-1)<<" speed "<<forward
             <<" m/s end "<<t.body.pose.o.x<<" "<<t.body.pose.o.z
             <<" contacts "<<contacts<<" max clearance m "<<peak<<std::endl;
    // The starting track crosses tile seams without solid obstacles.
    return reversed && first && contacts && forward>0 && peak<.12f ? 0 : 1;
}
