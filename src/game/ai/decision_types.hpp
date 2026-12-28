// Public profiles are compiled once. Only small, private per-observer state
// travels through the authority checkpoint, never the client snapshot.
#pragma once
#include "../../range/math.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
namespace top::range::ai {
enum class Mode { autonomous,directed,strict,scripted,passive };
enum class Permission { never,hold,retaliate,identified,custom };
enum class Task { duty,observe,investigate,protect,reload,engage,count };
enum class Why { routine,unknown,stale,restricted,waiting,tracking,covered,empty,incapable,human,blocked,script,complete };
inline constexpr const char* tasks[]={"duty","observe","investigate","protect","reload","engage"};
inline constexpr const char* reasons[]={"following orders","unknown identity","lost sight","order restriction","reacting","tracking","obstructed","no ammunition","incapacitated","human control","movement blocked","script","complete"};
constexpr int actions=int(Task::count);
using Scores=std::array<float,actions>;
struct Behaviour {
    std::string id;
    Mode control=Mode::directed;
    Permission engagement=Permission::identified;
    bool investigate=false,pursue=false,protect=true,interrupt=true;
    int idle=100,routine=50,alert=20,combat=10,reaction=28,fresh=12,interval=16,deadline=200;
    float accuracy=.76f,awareness=.65f,confidence=.6f,initiative=.5f,discipline=.8f,caution=.6f,composure=.65f,experience=.5f;
    float turn=3.4f,settle=.08f,disturb=.35f,margin=.1f,leash=20,reach=120,tolerance=.035f;
    Scores weights{.12f,.60f,.75f,1.3f,.96f,1};
};
struct Decisions {
    bool script=false;
    int respawn=0;
    std::vector<Behaviour> profiles;
    std::vector<int> assignment;
    bool enabled()const{return !profiles.empty();}
};
struct Choice {
    int policy=-1,focus{},requested=-1;
    bool release{},paused{};
    Task task=Task::duty;
    Why reason=Why::routine;
    Vec point{},anchor{};
    int64_t next{},last=-1,ready{},seen=-1,danger=-1,fire{},progress{},stimulus=-1;
    float stress{},distance{};
    Scores scores{},bias{};
    unsigned revision{};
    bool operator==(const Choice&)const=default;
};
}
