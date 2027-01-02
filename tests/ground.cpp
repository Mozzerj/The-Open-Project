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
        check(library.missions.contains("sandbox.test") && mission.noclip && mission.flightMultiplier==5000,
              "Expected the release free-roam mission");
    }
    mission.install();
    Scene scene(mission.layout);
    mission.deformable=true; // This probe explicitly exercises physical ground.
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
    std::cout<<"Checked "<<checked<<" survey nodes\n";
    // Find a firm comparison site away from spawn.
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
    auto mark=soil.sample(at);
    check(mark.wear()>.5f,"Repeated traffic did not wear a trail");
    auto changed=island::wornPatch({int(at.x),int(at.z),32},patch,soil);
    // Regional cells keep their original blend, with per-vertex traffic
    // instead of a single replacement material for the entire 2 m quad.
    float expected=soil.regional() ? patch->mesh.front().material : 24.f;
    check(changed!=patch && changed->mesh.front().material==
          terrainMaterial(expected,soil.regional() ? mark.snow : 0,.32f*mark.wear()),"Trail lost on mesh");
    Soil::Layers layers;
    soil.profile(at,80,nullptr,nullptr,&layers);
    if(mark.wear()>.6f) check(layers.exposed==SurfaceType::dirt,"Worn grass did not expose dirt");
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
    if(!m.environment.empty()) {
        // Use the same input on an open reach of peat and on firm forest soil.
        // Do not assume that mud always stops the vehicle.
        auto run=[&](Vec start,const Truck* spawn=nullptr) {
            soil=Soil{};
            soil.start(scene.world.soilArea);
            Player person;
            person.feet=start;
            for(int i=0;i<120;++i) {
                scene.world.tick(person,{forward});
                soil.commit();
            }
            auto foot=infantry::length(person.feet-start);
            check(foot>0 && !soil.tiles.empty(),"Missing foot movement");
            soil=Soil{};
            soil.start(scene.world.soilArea);
            VehiclePhysics rig;
            rig.enabled=true;
            rig.truck=spawn ? *spawn : Truck(VehicleType::direct,start+Vec{0,1,0});
            rig.truck.park=false;
            rig.truck.running=true;
            workStats={};
            auto report=[](const char* phase,int ticks){
                const auto& w=workStats;
                std::cout<<phase<<" ticks "<<ticks<<" updates "<<w.patches<<" samples "<<w.heightSamples
                         <<" ms/tick collision "<<w.collision/ticks<<" sampling "<<w.heightSampling/ticks
                         <<" upload "<<w.heightUpload/ticks<<" notify "<<w.shapeNotify/ticks<<" solve "<<w.solve/ticks<<std::endl;
                workStats={};
            };
            for(int i=0;i<420;++i) {
                rig.step(scene.world,{.throttle=i<120 ? 0.f : 1.f},{});
                soil.commit();
                if(i==119) report("settle",120);
            }
            report("drive",300);
            int rut=0;
            for(auto& [key,tile]:soil.tiles)
                for(auto& [offset,node]:tile.nodes) rut=std::max(rut,node.depth);
            auto distance=infantry::length(rig.truck.body.pose.o-start);
            check(std::isfinite(distance) && !soil.tiles.empty(),"Missing wheel contact");
            std::cout<<"At "<<start.x<<" "<<start.z<<" walk m "<<foot<<" truck displacement m "
                     <<distance<<" rut mm "<<rut<<std::endl;
            if(spawn) {
                for(int i=0;i<1200;++i) {
                    rig.step(scene.world,{.throttle=1.f},{});
                    soil.commit();
                }
                report("extended",1200);
                auto end=rig.truck.body.pose.o;
                check(std::isfinite(end.x+end.y+end.z),"Invalid final position");
                std::cout<<"Mission drive after 15 s "<<end.x<<" "<<end.y<<" "<<end.z
                         <<" speed "<<rig.truck.speed()<<std::endl;
            }
            return Road::sample(start,&soil,80);
        };
        Vec peat{};
        bool selected=false;
        for(int i=0;i<int(m.cells.size()) && !selected;++i) {
            if(m.columns[m.cells[i]].cover!=SurfaceType::deep) continue;
            float x=(i%m.side)*2.f*m.half/(m.side-1)-m.half-m.originX;
            float z=(i/m.side)*2.f*m.half/(m.side-1)-m.half-m.originZ;
            if(soil.area.material(x,z)!=SurfaceType::deep || !scene.world.terrain.contains(x,z,16)) continue;
            float y=scene.world.terrain.ground(x,z);
            if(y+island::activeMap().roadLevel<=m.level(x+m.originX,z+m.originZ)+.1f) continue;
            bool clear=true;
            scene.world.terrain.landmarks->visit(x-3,z-10,x+3,z+4,[&](const Landmark&){clear=false;});
            if(clear) {peat={x,y,z};selected=true;}
        }
        check(selected,"Missing peat trial");
        auto firm=run(at),wet=run(peat);
        check(wet.resistance>firm.resistance,"Wet ground has no consequence");
        if(scene.world.vehicles) {
            const auto& vehicle=scene.world.initialVehicle;
            auto origin=vehicle.body.pose.o;
            origin.y=scene.world.terrain.ground(origin.x,origin.z);
            std::cout<<"Mission spawn with "<<vehicle.spec().count<<" wheels"<<std::endl;
            run(origin,&vehicle);
        }
    }
    std::cout<<"PASS remote footsteps, suspension, terrain mesh, late join and restore\n";
}
