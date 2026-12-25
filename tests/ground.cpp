// Terrain authors run this on a baked package. The real loader, shared mesh,
// character, Jolt and LAN paths must agree without opening a graphics device.
#include "../src/range/replication.hpp"
#include "../src/range/content.hpp"
#include "../src/range/landscape.hpp"
#include <iostream>
using namespace top::range;
using top::content::check;

int main(int argc,char** argv) {
    check(argc==3,"Expected Mods folder and qualified mission ID");
    data::Library library("assets/package.json",argv[1]);
    auto& mission=library.missions.at(argv[2]);
    mission.install();
    Scene scene(mission.layout);
    mission.prepare(scene);
    auto& plan=island::activeMap().plan;
    auto& m=plan.ground;
    Soil soil;
    soil.start(scene.world.soilArea);
    scene.world.terrain.soil=&soil;
    check(m.side && soil.area.map==&m,"Missing material survey");
    int checked=0;
    for(int j=0;j<m.side;++j) for(int i=0;i<m.side;++i) {
        int x=i*2*m.half/(m.side-1),z=j*2*m.half/(m.side-1);
        x-=m.half; z-=m.half;
        Vec p{float(x-m.originX),0,float(z-m.originZ)};
        if(soil.area.contains(p.x,p.z)) continue;
        auto& c=m.columns[m.cells[j*m.side+i]];
        auto profile=soil.profile(p,80);
        check(soil.area.material(p.x,p.z)==c.cover && profile.depth<=c.rockDepth() &&
              profile.moisture>=0 && profile.moisture<=1 && profile.grip>=0 &&
              island::finishAt(plan,x,z,2)==c.finish(),"Surface mismatch");
        ++checked;
    }
    check(soil.tiles.empty(),"Read allocated state");
    std::cout<<"Checked "<<checked<<" survey nodes outside the fine corridor\n";
    // Koivu origin is offset. Find soft ground away from the pinned kilometre.
    Vec at{};
    bool found=false;
    for(int z=0;z<3000 && !found;z+=64) for(int x=800;x<5000;x+=64) {
        float y=scene.world.terrain.ground(x,z);
        if(soil.area.material(x,z)!=SurfaceType::grass || y+island::activeMap().roadLevel<5) continue;
        if(std::abs(y-scene.world.terrain.ground(x,z+6))>.2f) continue;
        at={float(x),y,float(z)};
        found=true;
        break;
    }
    check(found,"No remote test area");
    auto grid=island::samplePatch({int(at.x),int(at.z),32});
    auto patch=island::compilePatch({int(at.x),int(at.z),32},grid);
    auto column=soil.area.column(at.x+1,at.z+1);
    check(column && patch->mesh.front().material==column->finish() &&
        patch->mesh.front().colour.x==column->brightness(),"Remote mesh");
    Player walker;
    walker.feet=at;
    for(int tick=0;tick<110;++tick) {
        scene.world.tick(walker,{forward});
        soil.commit();
    }
    check(!soil.tiles.empty(),"Foot contact");
    soil=Soil{}; soil.start(scene.world.soilArea);
    VehiclePhysics fleet;
    fleet.enabled=true;
    fleet.truck=Truck(VehicleType::direct,{at.x,at.y+1,at.z});
    fleet.truck.park=false;
    for(int tick=0;tick<180;++tick) {
        fleet.step(scene.world,{},{});
        soil.commit();
    }
    check(!soil.tiles.empty(),"Remote suspension contact");
    Soil peer;
    peer.start(soil.area);
    for(auto& [tile,bounds]:soil.changed) {
        lan::Packet packet;
        packet.terrain(soil,tile,{0,0,79,79},true);
        lan::Packet in(packet.words.data(),int(packet.words.size()*4));
        in.terrain(peer);
        in.finish();
    }
    check(peer.tiles==soil.tiles,"Remote baseline");
    auto bytes=soil.save();
    check(peer.restore(bytes) && peer==soil,"Remote save");
    bytes[4]^=1;
    check(!peer.restore(bytes) && peer==soil,"Wrong survey revision accepted");
    std::cout<<"PASS remote footsteps, suspension, terrain mesh, late join and restore\n";
}
