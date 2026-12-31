// World shares immutable package sources. Each RangeState owns its own JS context.
// Only snapshots and bounded commands cross the simulation boundary.
#pragma once
#include <map>
#include <vector>
#include <cstdint>
#include <memory>
#include <string>

namespace top::range {
// A live camera host grants these controls for one mission dispatch only.
struct PresentationInput {
    struct Pedals {
        float throttle{},steer{},brake{};
        bool active{};
        bool operator==(const Pedals&) const = default;
    };
    std::vector<Pedals> vehicles;
    bool cameraChanged{};
    bool operator==(const PresentationInput&) const = default;
    float x{},y{},z{},yaw{},pitch{};
};
inline constexpr size_t maxProgressBytes=256*1024;
struct MissionProgram {
    std::string name,source;
    std::map<std::string,std::string,std::less<>> modules;
    int version{},saveSeconds=30;
    bool campaign{},observer{};
};
struct VehiclePhysics;
struct AirState;
struct Weather;
namespace ai {struct Knowledge;}
namespace nav {struct Topology;}
struct World;
struct Soil;
struct MissionInput {
    double tick,x,y,z;
    int score,vehicle;
    const VehiclePhysics* fleet{};
    const AirState* air{};
    PresentationInput* presentation{};
    ai::Knowledge* senses{};
    const nav::Topology* topology{};
    double friendlyScore{},hostileScore{};
    const Weather* weather{};
    std::int64_t environmentTick{};
    const World* map{};
    Soil* ground{};
};
struct MissionScript {
    struct Route {
        std::vector<std::pair<float,float>> points;
        bool loop{};
        size_t next{};
        bool operator==(const Route&) const = default;
    };
    std::map<std::uint32_t,Route> routes;
    struct VehicleOrder {
        int leader{};
        float speed{},gap{};
        Route path;
        // An empty path means a pilot is supplying normalized controls.
        float power{},steering{},elevator{},aileron{},rudder{};
        bool gearUp{};
        bool operator==(const VehicleOrder&) const = default;
    };
    struct Seat {
        int actor,vehicle,index;
        bool operator==(const Seat&) const = default;
    };
    std::vector<Seat> seats;
    std::map<int,VehicleOrder> drivers;
    bool changedRoutes=false;
    struct Engine;
    std::unique_ptr<Engine> engine;
    struct AirCommand {
        int action;
        float x,y,z,radius;
        bool operator==(const AirCommand&) const = default;
    };
    std::vector<AirCommand> pendingAir;
    // A local test may request one named structural failure per tick.
    // The simulation applies it only after the script returns successfully.
    int separateVehicle=-1,separateSection=-1;
    int commands{};
    std::string objective,snapshot;
    MissionScript();
    ~MissionScript();
    MissionScript(MissionScript&&) noexcept;
    MissionScript& operator=(MissionScript&&) noexcept;
    const PresentationInput* view() const;
    bool observationEnded() const;
    void advance(const MissionProgram&,MissionInput);
    bool operator==(const MissionScript& other) const {
        return drivers==other.drivers && seats==other.seats && routes==other.routes && commands==other.commands && objective==other.objective && snapshot==other.snapshot;
    }
};
}
