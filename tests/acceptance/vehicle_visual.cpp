// Check the exact visual inputs consumed by both renderers. Use the normal
// vehicle definitions and both authored and fallback display paths.
#include "../../src/range/scene.hpp"
#include "../../src/range/vehicle_view.hpp"
#include <iostream>
using namespace top::range;
int main() {
    Truck t(VehicleType::walk,{});
    VehicleVisual view;
    auto expect=[&](bool dirty,bool far=false) {
        if(view.update(t,far,true)!=dirty) throw std::runtime_error("Vehicle geometry invalidation");
    };
    expect(true);
    t.fuel-=1; t.temperatureC+=1; t.chargeAh+=1; t.shock=1;
    t.loads[0]=80; t.wheels[0].slip=.4f; t.wheels[0].contact=true;
    t.running=true;
    expect(false);
    t.wheels[0].pose.o.y+=.03f; expect(true);
    t.panels[0].amount=.5f; expect(true);
    t.turretYaw=.1f; expect(true);
    t.service.cargoLayout=true; expect(true);
    t.rpm=500; expect(true);
    expect(true,true);
    t.rpm=800; expect(false,true);
    t.service.line.point=0; expect(true,true);
    t.service.line.tension=10; expect(false,true);
    t.service.line.fixed.x=1; expect(true,true);
    t.service.line.secured=true; expect(true,true);
    t.sections.resize(t.condition.size());
    t.sections[0].dent=.1f; expect(true,true);
    t.sections[0].mark.x=.1f; expect(true,true);
    t.loose.push_back({0,t.body,1}); t.sections[0].detached=0; expect(true,true);
    t.loose[0].body.pose.o.z+=1; expect(true,true);
    t.sections[0].fire=.8f; expect(false,true);
    Truck utilityTruck;
    if(!view.update(utilityTruck,false,false)) return 1;
    utilityTruck.park=false;
    if(!view.update(utilityTruck,false,false)) return 1;
    std::cout<<"PASS vehicle visual changes and mechanical isolation\n";
}
