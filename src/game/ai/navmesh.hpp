// Shared public navigation settings and tile interface. The runtime and
// compiler exchange surface samples, never pointers into a render mesh.
#pragma once
#include "../../range/math.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>
#include <string>
namespace top::range::nav {
struct Profile {
    std::string id;
    float radius=.32f,height=1.82f,step=.28f,grade=.7f,depth=.8f,cell=.5f;
    float region=128,cover=12,drag=2,turn=3,avoid=1.25f;
    int retry=50,timeout=300,tiles=16,refresh=100;
    bool doors=true,vehicle=false;
    std::array<float,12> costs{1,1,1,1.2f,1.15f,1.6f,2,5,1.5f,1.6f,2,1.3f};
};
struct Settings {
    std::vector<Profile> profiles;
    std::vector<int> assignment;
    std::vector<Vec> cover;
    std::vector<std::vector<Vec>> patrol;
    bool script=false;
    bool enabled()const{return !profiles.empty();}
};
enum class Status {idle,moving,reached,blocked,waiting,door,failed};
inline constexpr const char* names[]={"idle","moving","reached","blocked","yield","door","failed"};
struct Route {
    std::vector<Vec> corners;
    Vec goal{},last{},cover{};
    Status status{};
    int cursor{},repairs{},nodes{},wait{},revision{};
    int64_t next{},progress{},checked{},claimed{};
    float cost{};
    bool operator==(const Route&)const=default;
};
struct Sample {float floor;unsigned char area;};
struct Mesh;
using Tile=std::shared_ptr<Mesh>;
Tile bake(Vec origin,int width,const Profile&,const std::vector<Sample>&);
bool path(const Tile&,Vec from,Vec to,const Profile&,std::vector<Vec>&,int& nodes);
}
