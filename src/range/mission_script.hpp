// World shares immutable package sources. Each RangeState owns its own JS context.
// Only snapshots and bounded commands cross the simulation boundary.
#pragma once
#include <map>
#include <memory>
#include <string>

namespace top::range {
struct MissionProgram {
    std::string name,source;
    std::map<std::string,std::string,std::less<>> modules;
};
struct MissionInput {
    double tick,x,y,z;
    int score,vehicle;
};
struct MissionScript {
    struct Engine;
    std::unique_ptr<Engine> engine;
    int commands{};
    std::string objective;
    MissionScript();
    ~MissionScript();
    MissionScript(MissionScript&&) noexcept;
    MissionScript& operator=(MissionScript&&) noexcept;
    void advance(const MissionProgram&,MissionInput);
    bool operator==(const MissionScript& other) const {
        return commands==other.commands && objective==other.objective;
    }
};
}
