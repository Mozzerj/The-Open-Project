#include "../src/range/scene.hpp"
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
    std::cout<<"PASS 3D terrain, camera, wall slide, sprint, jump, crouch and replay\n";
}
