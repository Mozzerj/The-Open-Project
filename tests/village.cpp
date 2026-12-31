// Headless village acceptance. Load the selected public mission and run actual
// movement, navigation, cover and sight through every compiled entrance.
// Use the staged game as cwd, optionally giving a renamed Creator preview root.
#include "../src/range/content.hpp"
#include "../src/range/session.hpp"
#include <iostream>

using namespace top::range;
using top::content::check;

int main(int argc,char** argv) try {
    auto id=argc>1?argv[1]:"bothnia.explore";
    data::Library index("assets/package.json",argc>2?argv[2]:"",true,{}, {},true);
    data::Library library(index.catalog,id,true,false);
    auto& mission=library.missions.at(id);
    // Free Roam has no squad. Provide one local controller for nav::follow
    // without changing the production mission or its package.
    auto data=mission.paths;
    data.perception.teams.assign(1,1);
    data.perception.groups.assign(1,1);
    BindingScope simulation(mission.resolve(0,&data));
    Scene scene(mission.layout);
    mission.prepare(scene);
    auto& w=scene.world;
    BindingScope scope(w.definitions());
    auto& map=island::activeMap();
    auto& site=map.plan.fixtures;
    check(!site.homes.empty(),"No compiled buildings");
    Vec origin{float(map.plan.origin.x),map.roadLevel,float(map.plan.origin.z)};
    nav::Settings cfg;
    nav::Profile profile;
    profile.id="walk";
    cfg.profiles.push_back(profile);
    size_t coverCount=0;
    for(auto& home:site.homes) {
        Vec centre=home.centre-origin;
        Vec door=home.entrance()-origin;
        Vec front=home.rotate({0,0,-1});
        Vec side=home.rotate({1,0,0});
        Vec outside=door+front*1.3f,inside=door-front*1.3f;
        float cost=0;
        check(std::abs(w.terrain.ground(centre.x,centre.z)-centre.y)<.01f,home.id+" uneven floor");
        check(w.clear(door,profile.height) && nav::straight(w,outside,inside,profile,cost),home.id+" blocked entrance");
        Vec jamb=door+side*(home.door*.5f+.3f);
        check(!w.clear(jamb,profile.height) &&
              !nav::straight(w,jamb+front,jamb-front,profile,cost),home.id+" missing jamb");
        Vec eyes{0,1.6f,0};
        check(island::ray(inside+eyes,front,2.6f,.01f)<0 &&
              island::ray(jamb+eyes-front,front,2,.01f)>0,home.id+" sight mismatch");
        check(island::ray(centre+eyes,{0,1,0},home.height,.01f)>0,home.id+" missing roof");
        CharacterMotion walker;
        walker.feet=outside;
        walker.yaw=std::atan2(-front.x,front.z);
        nav::Cache cache;
        std::vector<nav::Route> routes(1);
        for(int tick=0;tick<350;++tick) {
            cache.begin(cfg,routes,tick);
            Input input{};
            nav::follow(cache,w,profile,routes[0],walker,inside,input,tick,routes,0);
            walker.movementKeys(input);
            check(w.tick(walker,input),home.id+" motion failed");
            if(routes[0].status==nav::Status::reached) break;
        }
        check(routes[0].status==nav::Status::reached,home.id+" AI failed to walk in");
        Vec target{};
        auto start=nav::ground(w,jamb+front*1.2f);
        if(nav::cover(w,cfg,profile,start,jamb-front*4+Vec{0,1,0},target,{},0,0)) ++coverCount;
    }
    check(coverCount==site.homes.size(),"Missing cover beside an entrance");
    std::cout<<"PASS "<<site.homes.size()<<" entrances, "<<coverCount<<" cover queries, "
             <<site.yards.size()<<" properties, "<<site.boxes.size()<<" shared static boxes\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
