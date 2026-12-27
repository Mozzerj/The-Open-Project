// Standalone collision regression. Include the Jolt adapter here so tests can
// inspect its private implementation without exposing physics handles to gameplay.
#include "../src/range/vehicle.cpp"
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <iostream>

using namespace top::range;
static float slope(int x,int z) { return x*.012f-z*.021f; }
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
int main() {
    Registry registry;
    SoilMap map;
    map.half=1024;
    map.side=2;
    map.cells.resize(4);
    map.habitats.resize(4);
    Soil soil;
    soil.area.map=&map;
    World world(Terrain{slope,1024,&soil,0,0,true});
    world.soilArea=soil.area;
    RigidWorld physics(world);
    VehiclePhysics fleet;
    fleet.enabled=true;
    fleet.truck.body.pose.o={0,1,0};
    fleet.others.emplace_back(VehicleType::walk,Vec{0,1,0});
    auto tick=[&]{
        workStats={};
        physics.activity(world.terrain,fleet);
        return workStats.patches;
    };
    auto write=[&](float x,float z,SoilNode node){
        auto [k,i]=soil.address({x,0,z});
        soil.record(k,i,node);
    };
    auto height=[&](int x,int z,int i,int j){
        return physics.rolling.at({x,z}).field->GetPosition(i,j).GetY();
    };
    // Cold work must be bounded and invisible to collision until activation.
    for(int i=0;i<16;++i) {
        workStats={};
        physics.activity(world.terrain,fleet,true);
        check(workStats.heightSamples==81*81,"Expected one cold field per tick");
        for(auto& [cell,patch]:physics.rolling)
            check(patch.id.IsInvalid(),"Cold field entered physics early");
    }
    check(physics.preparedFields,"Cold fields never ready");
    write(1,1,{30});
    ++soil.revision;
    tick();
    check(workStats.heightSamples==81*81 && std::abs(height(0,0,10,10)-slope(1,1)+.03f)<.001f,
          "Cold edit was stale or rebuilt unchanged neighbours");
    write(1,1,{});
    ++soil.revision;
    tick();
    // Start the first-edit checks below with pristine revision history.
    soil=Soil{};
    soil.area.map=&map;
    fleet.truck.body.pose.o=fleet.others.front().body.pose.o={100,1,100};
    tick();
    fleet.truck.body.pose.o=fleet.others.front().body.pose.o={0,1,0};
    tick();
    // A broad box hit can precede the actual surface. Require the exact
    // body among candidates and compare its height to the authoritative soil.
    auto probe=[&](float x,float z) {
        JPH::RayCast ray{{x,10,z},{0,-20,0}};
        JPH::AllHitCollisionCollector<JPH::RayCastBodyCollector> broad;
        physics.system.GetBroadPhaseQuery().CastRay(ray,broad);
        JPH::RayCastResult hit;
        check(physics.system.GetNarrowPhaseQuery().CastRay(JPH::RRayCast(ray),hit),"Missing Jolt surface");
        check(std::any_of(broad.mHits.begin(),broad.mHits.end(),[&](auto& b){
            return b.mBodyID==hit.mBodyID && b.mFraction<=hit.mFraction+.00001f;
        }),"Broad phase missed exact body");
        check(std::abs(10-20*hit.mFraction-world.terrain.ground(x,z))<.001f,"Jolt height mismatch");
    };
    probe(0,0);
    check(tick()==0 && !workStats.heightSamples,"Idle work");
    write(0,0,{0,10,20,30});
    ++soil.revision;
    check(!tick() && !workStats.heightSamples && !soil.changed.empty(),"Non-depth edit");
    auto clean=soil.save();
    write(0,0,{90});
    ++soil.revision;
    check(tick()==4 && workStats.heightSamples==4*81*81,"First edit on all corner owners");
    for(int z=-1;z<=0;++z) for(int x=-1;x<=0;++x)
        check(std::abs(height(x,z,-80*x,-80*z)+.09f)<.001f,"Corner seam");
    write(0,-1,{70});
    ++soil.revision;
    check(tick()==2,"Edge owners");
    float error=0;
    for(int pass=0;pass<1000;++pass) {
        write(2,2,{pass%2 ? 110 : -70});
        write(2.1f,2,{65});
        ++soil.revision;
        // Samples 20 and 21 straddle two 3-wide Jolt blocks. Only the
        // first pass changes both. Reuse the exact border on every upload.
        const unsigned expected=pass==0 ? 2u : 1u;
        check(tick()==1 && workStats.heightSamples==expected,"Unmerged or oversized edit");
        for(int j=16;j<=24;++j) for(int i=16;i<=24;++i)
            error=std::max(error,std::abs(height(0,0,i,j)-world.terrain.ground(.1f*i,.1f*j)));
    }
    probe(2,2);
    std::cout<<"Peak collision error "<<error*1000<<" mm"<<std::endl;
    check(error<.001f,"Repeated compression drift");
    write(1,1,{80});
    ++soil.revision;
    write(7,7,{50});
    ++soil.revision;
    check(tick()==1 && workStats.heightSamples==81*81 && std::abs(height(0,0,10,10)-slope(1,1)+.08f)<.001f,"Skipped edit");
    fleet.truck.body.pose.o=fleet.others.front().body.pose.o={100,1,100};
    tick();
    check(!physics.rolling.contains({0,0}),"Old patch retained");
    fleet.truck.body.pose.o={0,1,0};
    tick();
    probe(7,7);
    check(std::abs(height(0,0,70,70)-slope(7,7)+.05f)<.001f,"Streamed rut lost");
    check(soil.restore(clean),"Restore failed");
    tick();
    check(std::abs(height(0,0,70,70)-slope(7,7))<.001f && !tick(),"Stale restored patch");
    // Identical revision numbers need not represent the same saved heights.
    write(1,1,{30});
    ++soil.revision;
    tick();
    auto snapshot=soil.save();
    check(soil.restore(clean),"Reset failed");
    write(1,1,{80});
    ++soil.revision;
    tick();
    check(soil.restore(snapshot),"Replacement failed");
    tick();
    check(std::abs(height(0,0,10,10)-slope(1,1)+.03f)<.001f,"Reused revision");
    fleet.truck.body.pose.o={1022,1,1022};
    tick();
    write(1023.9f,1023.9f,{100});
    ++soil.revision;
    check(tick()==1 && std::abs(height(127,127,80,80)-slope(1024,1024)+.1f)<.001f,"Map corner");
    static unsigned visits;
    Landmarks scenery;
    scenery.stream=[](int,int)->const std::vector<Landmark>& {
        static const std::vector<Landmark> empty;
        ++visits;
        return empty;
    };
    world.terrain.landmarks=&scenery;
    fleet.truck.body.pose.o=fleet.others.front().body.pose.o={0,1,0};
    physics.follow(world.terrain,fleet);
    check(visits==4,"Overlapping fleets or aligned boundaries revisited scenery");
    physics.follow(world.terrain,fleet);
    check(visits==4,"Empty scenery cells rebuilt");
    std::cout<<"PASS shared collision, seams, skipped edits, streaming and restore\n";
}
