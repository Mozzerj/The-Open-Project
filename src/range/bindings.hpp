// Scene, simulation and worker entry points pin a resolved set of mission definitions.
// Legacy free functions borrow it for the current call. World owners retain the data.
#pragma once
#include <memory>
#include "../engine/public/simulation.hpp"
#include <utility>
#include "../engine/runtime/session.hpp"

namespace top::content {struct PackageLock;}
namespace top::range {
namespace infantry {struct Human;}
namespace island {struct Meridia;}
namespace koivu {struct Sector;}
struct SessionAssets;
struct VehicleSpec;
struct StockPlan;
struct EquipmentDefaults;
struct Treatments;
struct Materials;
struct Bindings {
    const std::uint64_t revision=next_world();
    Bindings()=default;
    Bindings(const Bindings&)=delete;
    std::shared_ptr<const content::PackageLock> packages;
    std::shared_ptr<const sim::Plan> simulation;
    std::shared_ptr<const SessionAssets> assets;
    std::shared_ptr<const infantry::Human> person;
    std::shared_ptr<const VehicleSpec> chassis;
    std::shared_ptr<const StockPlan> stock;
    std::shared_ptr<const EquipmentDefaults> equipment;
    std::shared_ptr<const Treatments> care;
    std::shared_ptr<const Materials> ground;
    std::shared_ptr<const island::Meridia> survey;
    std::shared_ptr<const koivu::Sector> sector;
};
using Snapshot=std::shared_ptr<const Bindings>;
inline thread_local Snapshot installed;
inline const sim::Response* responseCurve(sim::Stage key,int actor=0){
    return installed && installed->simulation ? installed->simulation->get(key,actor) : nullptr;
}
class BindingScope {
    Snapshot previous;
    bool changed;
public:
    explicit BindingScope(const Snapshot& next):changed(installed!=next) {
        if(changed) previous=std::exchange(installed,next);
    }
    ~BindingScope() { if(changed) installed=std::move(previous); }
    BindingScope(const BindingScope&)=delete;
    BindingScope& operator=(const BindingScope&)=delete;
};
}
