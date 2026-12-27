// VehicleSpec owns immutable damage data. Truck owns the changing values.
// The catalogue translates public part names to slots once during loading.
#pragma once
#include "../../range/impact_material.hpp"
#include <string>
#include <vector>
namespace top::range {
struct RigidState {
    infantry::Frame pose;
    Vec velocity{},spin{};
    bool operator==(const RigidState&) const = default;
};
enum class DamageMode { components, threshold, disabled };
struct DamageZone {
    std::string id,kind,mesh;
    int parent=-1,input=-1;
    Vec centre{},half{};
    float armour{},resistance=1,strength{},mass{},ignition{},capacity{},loss{},heat{},spread{};
    float exposure{};
    // Cosmetic response follows the damage zone through all attached boxes.
    Skin skin{};
    enum class Impact { inherit,metal,ordinary } impact=Impact::inherit;
};
struct DamageProfile {
    DamageMode mode=DamageMode::components;
    std::vector<DamageZone> zones;
    int battery=-1,drive=-1,cooling=-1,steering=-1,brakes=-1,rack=-1;
    float overheat=135,thermalLoss=.02f;
    float crash=.55f,fireRate=.05f,burnRate=.2f,suppression{},dent=.035f;
    int index(std::string_view name) const {
        for(int i=0;i<int(zones.size());++i) if(zones[i].id==name) return i;
        return -1;
    }
};
struct SectionState {
    float bond=1,fire{},resource{},dent{};
    Vec mark{};
    int detached=-1;
    bool spent{};
    bool operator==(const SectionState&) const = default;
};
// A separated branch retains its original slot identity on its owning host.
struct LooseSection {
    int root{};
    RigidState body{};
    float kg{};
    bool operator==(const LooseSection&) const = default;
};
}
