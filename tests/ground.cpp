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
    if(std::string(argv[1]).empty()) {
        check(library.missions.size()==1 && mission.noclip && mission.flightMultiplier==5000,
              "Expected the release free-roam mission");
    }
    mission.install();
    Scene scene(mission.layout);
    mission.prepare(scene);
    auto& plan=island::activeMap().plan;
    auto& m=plan.ground;
    Soil soil;
    soil.start(scene.world.soilArea);
    scene.world.terrain.soil=&soil;
    check(m.side && soil.area.map==&m,"Missing material survey");
    if(!m.routes.spans.empty()) {
        std::vector<float> peak(m.routes.sections.size());
        for(auto& span:m.routes.spans) {
            auto& section=m.routes.sections[span.section];
            float len=std::sqrt(1/span.inv);
            float x=span.x+.5f*span.dx,z=span.z+.5f*span.dz;
            check(m.routes.at(x,z).column>=0,"Missing route");
            auto y=[&](float t){return island::survey(plan,span.x+t*span.dx,span.z+t*span.dz).land.metres;};
            auto& grade=peak.at(span.section);
            grade=std::max(grade,std::abs(y(1)-y(0))/len);
            check(section.centre>=0 && std::isfinite(grade),"Invalid surface");
        }
        for(auto grade:peak) std::cout<<"Peak sampled segment grade "<<grade<<std::endl;
    }
    int checked=0;
    for(int j=0;j<m.side;++j) for(int i=0;i<m.side;++i) {
        int x=i*2*m.half/(m.side-1),z=j*2*m.half/(m.side-1);
        x-=m.half; z-=m.half;
        Vec p{float(x-m.originX),0,float(z-m.originZ)};
        if(soil.area.contains(p.x,p.z)) continue;
        auto& c=m.at(float(x),float(z));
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
    auto tracked=library.catalog.records.at("core.carrier");
    tracked.values["part.drive.track_pitch_m"]="1.2";
    auto belt=data::vehicle(tracked,true);
    check(belt.patchLength(8000,false)==1.2f && belt.patchLength(8000,true)==1.2f,"Belt support length");
    ContactPatch tread{at,{0,0,1},belt.trackPitch,.5f,42000,1,.12f};
    check(std::abs(tread.pressure()-70)<.01f,"Belt pressure");
    for(int i=0;i<40;++i) { soil.submit(tread); soil.commit(); }
    check(soil.sample(at).wear()>.5f,"Repeated traffic did not wear a trail");
    auto changed=island::wornPatch({int(at.x),int(at.z),32},patch,soil);
    check(changed!=patch && changed->mesh.front().material==24,"Trail lost on mesh");
    Soil restored;
    restored.start(soil.area);
    check(restored.restore(soil.save()) && restored.sample(at)==soil.sample(at),"Trail lost on reload");
    soil=Soil{}; soil.start(scene.world.soilArea);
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
