// The fleet acceptance executable samples adapter phases and wheel queries.
// Define TOP_FLEET_PROFILE on the adapter only. Normal builds have no timers here.
#pragma once
#include "profile.hpp"

namespace top::range {
struct FleetProbe {
    double wheels{},update{},input{},readback{},collision{};
    std::uint64_t casts{},groups{},direct{},reuse{},planar{};
    double forces{},support{},sleep{};
    std::uint64_t forceSteps{},switches{},idleTicks{};
    float load{},slip{},driveImpulse{};
};
inline thread_local FleetProbe fleetProbe;
}
#ifdef TOP_FLEET_PROFILE
#define TOP_FLEET_TIME(name) ScopeTime measure_##name{fleetProbe.name}
#define TOP_FLEET_COUNT(name) ++fleetProbe.name
#else
#define TOP_FLEET_TIME(name) ((void)0)
#define TOP_FLEET_COUNT(name) ((void)0)
#endif
