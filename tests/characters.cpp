// The Vulkan regression runner submits two Sandbox crowds through the real
// presentation path. Crossing joint pages used to exhaust descriptor slots.
#include "../src/range/client.hpp"
#include "../src/range/content.hpp"
#include <iostream>

using namespace top::range;
int main() try {
    data::Library library("assets/package.json","assets/maps/sandbox/package.json");
    auto& mission=library.missions.at("sandbox.test");
    BindingScope active(mission.resolve());
    Scene scene(mission.layout);
    mission.prepare(scene);
    gpu::Device device;
    device.offscreen=true;
    Presentation view(&device,scene.world,scene.collision,scene.mesh);
    Simulation sim(scene.world,scene.collision,Capture::diagnostic);
    Inventory kit;
    auto camera=sim.player();
    camera.feet={0,0,48};
    camera.pitch=-.23f;
    std::vector<infantry::Body> people;
    auto capture=[&](unsigned count) {
        while(people.size()<count) {
            int i=int(people.size());
            auto actor=camera;
            actor.feet={1.27f*(i%22-10),0,26.f-1.6f*(i/22)};
            actor.yaw=infantry::pi+(i%3-1)*.35f;
            actor.pitch=0;
            actor.stride=float(i%10)*.1f;
            actor.gait={0,0,1};
            actor.velocity={0,0,3.6f};
            auto& body=people.emplace_back();
            body.host=Store::player;
            body.kit=infantry::Kit::read(kit,Store::player);
            body.kit.rifle=-1;
            if(i%3==0) body.kit.vest=-1;
            body.joints=infantry::worldPose(actor,scene.world);
        }
        view.draw(camera,640,400,false,{}, {},false,{people,1,count},false,{},&kit);
        return view.capture(640,400);
    };
    auto empty=capture(0);
    auto standard=capture(132);
    auto large=capture(264);
    if(empty==standard || standard==large || large!=capture(264))
        throw std::runtime_error("Unexpected Sandbox crowd image");
    std::cout<<"PASS Vulkan 132 and 264 skinned characters, repeat frame\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
