#include "../src/range/sight.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace top::range;
using namespace std::chrono_literals;
#define CHECK(e) do { if (!(e)) throw std::runtime_error(#e); } while (false)

int main() {
    Scene scene;
    auto& world=scene.world;
    CHECK(scene.mesh.size()%3==0 && !scene.mesh.empty());
    CHECK(world.clear(Player{}.feet,1.82f));
    // Test each terrain triangle's centroid against the collision surface.
    for (std::size_t i=0;i<scene.mesh.size();i+=3) {
        if (scene.mesh[i].material!=1) continue;
        auto p=(scene.mesh[i].pos+scene.mesh[i+1].pos+scene.mesh[i+2].pos)*(1.f/3);
        CHECK(std::abs(p.y-ground(p.x,p.z))<.0001f);
    }
    CHECK(bearing(0)==0 && bearing(-.001f)==0 && bearing(-1.5707963f)==270);
    CHECK(bearing(1.5707963f)==90 && bearing(-3.1415926f)==180);
    Player observer;
    Sight ridge(scene.mesh);
    CHECK(std::abs(ridge.measure(observer)-observer.eye/std::sin(-observer.pitch))<.001f);
    observer.pitch=1.4f;
    CHECK(ridge.measure(observer)<0);
    // A thin, non-colliding surface covers the more distant surface.
    Mesh fixture;
    auto surface=[&](float z) {
        for (Vec v : {Vec{-2,0,z},Vec{2,0,z},Vec{0,3,z}})
            fixture.push_back({v,{},0});
    };
    surface(-20);
    for (int i=0;i<32;++i) surface(-40);
    surface(8);
    surface(17.99f); // clipped by the camera
    observer.pitch=0;
    CHECK(Sight(fixture).measure(observer)==10);
    observer.feet.x=3;
    CHECK(Sight(fixture).measure(observer)<0);
    Simulation optics(world);
    Input held{0,100,-100,true};
    CHECK(optics.pump(30ms,held) && optics.player().observing);
    CHECK(std::abs(optics.player().yaw-.055f)<.00001f);
    CHECK(std::abs(optics.player().pitch-.020f)<.00001f);
    held.observing=false;
    CHECK(optics.pump(10ms,held) && !optics.player().observing && optics.verify());
    Player p;
    CHECK(!world.tick(p,{256}) && p==Player{});
    CHECK(world.tick(p,{0,714,-1500}) && p.pitch>1.48f);
    for(int i=0;i<100;++i) CHECK(world.tick(p,{forward}));
    CHECK(p.feet.x>3 && std::abs(p.feet.z-18)<.1f);
    CHECK(world.tick(p,{reset}) && p==Player{});
    for(int i=0;i<25;++i) CHECK(world.tick(p,{crouch}));
    CHECK(p.eye<1.1f);
    CHECK(world.tick(p,{jump}));
    CHECK(!p.grounded && p.feet.y>0);
    for(int i=0;i<100;++i) CHECK(world.tick(p,{}));
    CHECK(p.grounded && p.feet.y==0);
    World wall;
    // Straight input must stay on the heading through starts, speed changes
    // and braking. Checking only the final position misses cancelling errors.
    for (int angle=-18; angle<=18; ++angle) {
        Player walker;
        walker.feet={};
        walker.yaw=angle*.17f;
        const float c=std::cos(walker.yaw), t=std::sin(walker.yaw);
        for (unsigned keys : {unsigned(forward),forward|sprint,forward|crouch,
                              unsigned(forward),0u}) {
            for (int tick=0;tick<35;++tick) {
                CHECK(wall.tick(walker,{keys}));
                CHECK(std::abs(c*walker.feet.x+t*walker.feet.z)<.0001f);
                CHECK(std::abs(c*walker.velocity.x+t*walker.velocity.z)<.0001f);
            }
        }
        CHECK(walker.velocity==Vec{});
    }
    // A diagonal approach must slide on the face rather than tunnel.
    Player diagonal;
    for (int i=0;i<50;++i) CHECK(wall.tick(diagonal,{forward|right}));
    CHECK(std::abs(length2(diagonal.velocity.x,diagonal.velocity.z)-3.6f*3.6f)<.001f);
    Player hillside;
    hillside.feet={62,ground(62,61),61};
    for(int i=0;i<180;++i) {
        CHECK(wall.tick(hillside,{left|sprint}));
        CHECK(hillside.grounded && hillside.feet.y==ground(hillside.feet.x,hillside.feet.z));
    }
    wall.solids.push_back({{-15,0,10},{15,4,11}});
    p=Player{};
    for(int i=0;i<240;++i) {
        CHECK(wall.tick(p,{forward|right|sprint}));
        CHECK(wall.clear(p.feet,p.eye+.14f));
    }
    CHECK(p.feet.z>=11.32f && p.feet.z<11.38f && p.feet.x>9);
    p=Player{};
    for(int i=0;i<3000;++i) CHECK(world.tick(p,{forward|sprint}));
    CHECK(p.feet.z>=-114 && p.feet.z< -113.8f);
    p=Player{};
    p.feet.x=6.7f;
    for(int i=0;i<300;++i) CHECK(world.tick(p,{forward|sprint}));
    CHECK(p.feet.z>=14.37f && p.feet.z<14.44f);
    // Cross each doorway, climb onto the landing, then back down.
    for (Vec depot : {Vec{-14,0,-12},Vec{19,0,-9}}) {
        Player walker;
        walker.feet=depot+Vec{2.5f,0,7};
        for (unsigned keys : {unsigned(forward),unsigned(back)}) {
            for(int i=0;i<320;++i) {
                float y=walker.camera().y;
                CHECK(world.tick(walker,{keys}));
                CHECK(walker.grounded && world.clear(walker.feet,1.82f));
                CHECK(std::abs(walker.camera().y-y)<.075f);
            }
            CHECK(std::abs(walker.feet.y-(keys==forward ? 2.7f : 0.f))<.001f);
        }
        CHECK(walker.feet.z>depot.z+6);
        walker.feet=depot+Vec{-2,2.7f,-4};
        walker.velocity={};
        for(int i=0;i<100;++i) CHECK(world.tick(walker,{back|sprint}));
        CHECK(walker.feet.y==2.7f && walker.feet.z<depot.z-2.6f);
        walker.feet=depot+Vec{-2,0,7};
        for(int i=0;i<340;++i) CHECK(world.tick(walker,{forward}));
        CHECK(walker.feet.y==0 && walker.feet.z<depot.z-4);
    }
    World steps;
    steps.solids.push_back({{-2,0,14},{2,.2f,17}});
    steps.solids.push_back({{-2,1.9f,14},{2,2.1f,17}});
    Player low;
    for(int i=0;i<50;++i) CHECK(steps.tick(low,{forward}));
    CHECK(low.feet.y==0 && low.feet.z>=17.32f);
    for(int i=0;i<100;++i) CHECK(steps.tick(low,{forward|crouch}));
    CHECK(low.feet.y==.2f && low.feet.z<16);
    for(int i=0;i<60;++i) CHECK(steps.tick(low,{}));
    CHECK(low.eye<1.6f && steps.clear(low.feet,low.eye+.14f));
    World ledge;
    ledge.solids.push_back({{-1,0,17},{1,1,19}});
    Player drop;
    drop.feet.y=1;
    CHECK(ledge.tick(drop,{jump}) && !drop.grounded);
    for(int i=0;i<80;++i) CHECK(ledge.tick(drop,{}));
    CHECK(drop.feet.y==1 && drop.grounded);
    for(int i=0;i<50;++i) CHECK(ledge.tick(drop,{forward}));
    CHECK(!drop.grounded && drop.feet.y>0);
    for(int i=0;i<60;++i) CHECK(ledge.tick(drop,{}));
    CHECK(drop.grounded && drop.feet.y==0);
    Simulation session(world);
    Input input{forward|sprint,24,-8};
    CHECK(session.pump(5ms,input) && input.mx==24);
    CHECK(session.pump(95ms,input) && input.mx==0 && session.ticks()==8);
    CHECK(session.pump(0ms,input) && session.ticks()==10);
    CHECK(std::abs(session.player().yaw-.0528f)<.0001f);
    for (int i=0;i<800;++i) {
        input={i==430 ? reset : forward, i%9-4, i%7-3};
        CHECK(session.pump(10ms,input));
    }
    CHECK(session.verify());
    std::cout<<"PASS 3D stairs, clearance, ledges, rangefinder, terrain, camera, wall slide, sprint, jump, crouch and replay\n";
}
