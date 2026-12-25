// vehicle.hpp and vulkan_resources.hpp use this file to accumulate scoped timings and workload counts.
// It uses thread-local counters and a monotonic clock for low-overhead sampling.
#pragma once
#include <chrono>
#include <cstdint>

namespace top::range {
// Read-only diagnostics. No timing data goes into world state or replay.
using ProfileClock=std::chrono::steady_clock;
inline double millisecondsSince(ProfileClock::time_point start) {
    return std::chrono::duration<double,std::milli>(ProfileClock::now()-start).count();
}
struct WheelSample {
    float load{},grip{},drag{},pressure{},patch{},sliding{},x{},z{};
    int depth{},packing{},churn{},material{};
};
struct FrameWork {
    WheelSample wheels[8]{};
    float throttle{},rolling{},belly{};
    int wheelCount{};
    double acquire{},submit{},present{};
    const char* mode="reference";
    bool submitted{},presented{};
    double soil{},prepare{},record{},wait{},uploads{},collision{},solve{},terrain{},rigid{},visibility{};
    uint64_t bytes{},soilBytes{},allocations{},sections{},patches{},gpuFrame{},frame{};
    double heightSampling{},heightUpload{},shapeNotify{};
    uint64_t heightSamples{};
    int ticks{};
};
inline thread_local FrameWork workStats;
struct ScopeTime {
    double& target;
    ProfileClock::time_point start=ProfileClock::now();
    ~ScopeTime() { target+=millisecondsSince(start); }
};
}
