// Compiled assembly and mission settings shared by the interaction, simulation
// and save paths. Only identifiers and changing quantities belong to a vehicle.
#pragma once
#include "damage.hpp"
#include "../../range/interaction.hpp"
namespace top::range {
enum class Tool { none, toolkit, field, materials, extinguisher, jack, mechanic };
struct RepairRule {
    float basic=.35f,field=.8f,seconds=45;
    bool replace{};
};
struct RecoveryPoint {
    std::string id;
    Vec at{};
    int part{};
    float limit{},pull{},length{},speed{};
};
struct ServiceProfile {
    std::vector<RepairRule> parts;
    std::vector<RecoveryPoint> points;
    float reach=2.6f,radius=8,scale=1,fieldSeconds=120,shopSeconds=240;
    float fuel=0,supply=0,charge=0,foam=0;
    int level{},kits{},foldSeat=-1;
    bool enabled=true,materials{},qualified{},mobileRebuild{},proximity{};
    float deckKg{},deckHeight{},deckLength{},deckWidth{};
    Vec site{};
    float siteRadius{};
};
struct WorkOrder {
    int actor{},part=-1;
    Action action{};
    float elapsed{},duration{};
    bool operator==(const WorkOrder&) const = default;
};
struct Cable {
    int point=-1,porter{},target{},socket=-1;
    Vec fixed{};
    float length{},tension{};
    bool reeling{},bar{},secured{};
    bool operator==(const Cable&) const = default;
};
struct ServiceState {
    WorkOrder job;
    int inspected=-1,reportTicks{},observer{};
    Cable line;
    float fuel{},supply{},charge{},foam{};
    int kits{};
    bool cargoLayout{};
    // A guest receives actions for the current ray without internal conditions.
    int offered=-1;
    unsigned mask{};
    bool operator==(const ServiceState&) const = default;
};
}
