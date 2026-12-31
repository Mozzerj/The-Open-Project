// Check the public survey reader and the same lattice interpolation used by
// walking and vehicle contacts. Use off-grid, rotated and neighbouring homes.
#include "../src/range/ground_cover.hpp"
#include "../src/range/map_height.hpp"
#include <iostream>
#include <set>

using namespace top::range;
static void require(bool valid,const char* message) {
    if(!valid) throw std::runtime_error(message);
}

// Optional integration pass over a compiled habitat map. Deliberately increase
// infill, saplings and clutter to exercise every placement path in the yards.
static void surveyCheck(const char* path) {
    auto config=std::make_shared<SessionAssets>();
    config->survey=path;
    config->regional=config->layered=true;
    config->density=1;
    for(auto& h:config->habitats) {
        h.saplings=h.infill=.8f;
        h.clumps=4;
    }
    auto bindings=std::make_shared<Bindings>();
    bindings->assets=config;
    BindingScope scope(bindings);
    auto map=std::make_shared<island::Meridia>();
    bindings->survey=map;
    auto terrain=island::surface();
    World world(terrain);
    auto& site=map->plan.fixtures;
    require(!site.homes.empty() && !site.yards.empty(),"Expected homes and yards");
    Vec origin{float(terrain.originX),map->roadLevel,float(terrain.originZ)};
    int floors=0,solid=0,canopy=0,grass=0;
    for(auto& h:site.homes) {
        auto p=h.centre-origin,r=h.extent()*.5f;
        require(std::abs(mapHeight(world,nullptr,p.x,p.z,0)-p.y)<.001f,"Mission height query differs");
        for(float z=p.z-r.z-1.5f;z<=p.z+r.z+1.5f;z+=.25f)
            for(float x=p.x-r.x-1.5f;x<=p.x+r.x+1.5f;x+=.25f) {
                require(std::abs(terrain.ground(x,z)-p.y)<.001f,"Uneven live floor");
                ++floors;
            }
    }
    std::set<Landmarks::Cell> cells,blocks;
    for(auto& yard:site.yards) {
        auto p=yard.centre-origin;
        float w=yard.width*.5f+4,d=yard.depth*.5f+4;
        for(int i=Landmarks::index(p.x-w);i<=Landmarks::index(p.x+w);++i)
            for(int j=Landmarks::index(p.z-d);j<=Landmarks::index(p.z+d);++j) {
                cells.emplace(i,j);
                blocks.emplace(int(std::floor(i/8.f)),int(std::floor(j/8.f)));
            }
    }
    for(auto [i,j]:cells) {
        for(auto& item:island::stand(i,j).solids) {
            auto c=item.centre()+origin,r=item.bounds.hi-item.centre();
            for(auto& y:site.yards)
                require(std::abs(c.x-y.centre.x)>y.width*.5f+r.x ||
                        std::abs(c.z-y.centre.z)>y.depth*.5f+r.z,"Solid vegetation or debris in yard");
            ++solid;
        }
        for(int x=i*64;x<i*64+64;x+=8) for(int z=j*64;z<j*64+64;z+=8)
            for(auto& clump:island::scatterClumps(x,z)) {
                auto c=clump.base+origin;
                require(!map->sites.bare(c.x,c.z),"Cover inside building");
                if(clump.form!=island::tuft || !map->sites.cleared(c.x,c.z,0)) continue;
                require(map->plan.ground.routes.at(c.x,c.z).column<0,"Grass on driveway");
                ++grass;
            }
    }
    for(auto [i,j]:blocks) for(int stride:{16,32,64})
        for(auto& t:island::crowns(i,j,stride)) {
            auto c=t.root+origin;
            require(!map->sites.cleared(c.x,c.z,0),"Distant crown in yard");
            ++canopy;
        }
    require(solid && canopy && grass,"Expected trees outside plots and grass inside yards");
    std::cout<<floors<<" floor samples, "<<solid<<" stand solids, "<<canopy<<" far trees, "<<grass<<" yard tufts\n";
}

int main(int argc,char** argv) try {
    island::SiteDetails site;
    auto read=[&](const char* text) {
        std::istringstream row(text);
        site.read("site_home",row,1024);
    };
    read("home 255.25 -256.75 31 10 16 4 2 2.2 .2 1 1 0 0");
    read("west -8 0 26 8 8 4 2 2.2 .2 0 0 0 0");
    read("east 8 0 30 8 8 4 2 2.2 .2 0 0 0 0");
    std::istringstream yard("80 48 32 32");
    site.read("site_yard",yard,1024);
    static const island::SiteGround ground{site};
    auto sample=[](int x,int z) {
        return ground.grade(x+256,z-256,35+.1f*x-.05f*z)-20;
    };
    Terrain terrain{*sample,1024};
    // A quarter-turn swaps the 10 and 16 m sides. Sweep the floor, walls
    // and 1.5 m beyond the door with a nonzero survey origin and height.
    for(float z=-7.25f;z<=5.75f;z+=.25f)
        for(float x=-10.25f;x<=8.75f;x+=.25f)
            require(std::abs(terrain.ground(x,z)-11)<.0001f,"Ground crosses the doorway or floor");
    require(ground.grade(-2,0,40)==26 && ground.grade(2,0,40)==30,"Pad levels");
    require(ground.grade(0,0,40)==28,"Overlapping shoulders");
    require(ground.grade(-16,0,40)==33 && ground.grade(-18,0,40)==40,"Falloff");
    require(ground.grade(400,300,17)==17 && ground.grade(70,70,23)==23,"Unrelated terrain changed");
    require(ground.bare(255,-252) && !ground.bare(80,48),"Grass mask");
    require(ground.cleared(80,48,0) && ground.grade(80,48,17)==17,"Graded entire garden");
    require(ground.cleared(63.5f,48,1) && !ground.cleared(62,48,1),"Neighbouring lot edge");
    std::reverse(site.homes.begin(),site.homes.end());
    island::SiteGround reverse{site};
    require(reverse.grade(0,0,40)==28 && reverse.grade(2,0,40)==30,"Order affected terrain");
    for(int i=1;i<argc;++i) surveyCheck(argv[i]);
    std::cout<<"PASS site ground\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
