// vehicle.hpp and vulkan_resources.hpp use this file to accumulate scoped timings and workload counts.
// It uses thread-local counters and a monotonic clock for low-overhead sampling.
#pragma once
#include <chrono>
#include <vector>
#include <cstdint>

namespace top::range {
// Read-only diagnostics. No timing data goes into world state or replay.
using ProfileClock=std::chrono::steady_clock;
// Diagnostics are on by default in standalone probes. Player and server
// entry points set their mode before measuring interactive work.
inline thread_local bool profiling=true;
inline ProfileClock::time_point profileStart() {
    return profiling ? ProfileClock::now() : ProfileClock::time_point{};
}
inline double millisecondsSince(ProfileClock::time_point start) {
    if(!profiling) return 0;
    return std::chrono::duration<double,std::milli>(ProfileClock::now()-start).count();
}
struct WheelSample {
    float load{},grip{},drag{},pressure{},patch{},sliding{},x{},z{};
    int depth{},packing{},churn{},material{};
};
// Fixed counters can be retained without copying the per-vehicle vector.
struct FrameCounters {
    float throttle{},rolling{},belly{};
    int wheelCount{};
    double acquire{},submit{},present{};
    const char* mode="reference";
    bool submitted{},presented{};
    double soil{},prepare{},record{},wait{},uploads{},collision{},solve{},terrain{},rigid{},visibility{};
    uint64_t bytes{},soilBytes{},allocations{},sections{},patches{},gpuFrame{},frame{};
    double heightSampling{},heightUpload{},shapeNotify{};
    uint64_t mappedLocal{},mappedHost{},deviceCopies{},uniformWrites{},pageHits{},pageSaved{},partialSaved{},plantSaved{},gridSaved{},fenceReady{};
    uint64_t shadowLayers{},rigidBytes{};
    uint64_t heightSamples{},terrainReuses{},pipelineBuilds{};
    // A pump advances at most eight steps. A held-camera benchmark has none.
    int ticks{},timed{};
    double tickMs[8]{};
    void completedTick(ProfileClock::time_point start) {
        if(profiling && timed<8) tickMs[timed++]=millisecondsSince(start);
    }
};
struct FrameWork : FrameCounters {
    std::vector<WheelSample> wheels;
    // Per-frame diagnostic only. Leave the recorded frame and network formats alone.
    struct Work { unsigned calls{}; uint64_t triangles{}; };
    struct Shadows { Work structures,models,pages,plants,moving,soil; };
    Shadows shadows[2]{};
};
inline thread_local FrameWork workStats;
inline void resetWorkStats() {
    auto samples=std::move(workStats.wheels);
    workStats={};
    workStats.wheels=std::move(samples);
}
struct ScopeTime {
    double& target;
    ProfileClock::time_point start=profileStart();
    ~ScopeTime() { target+=millisecondsSince(start); }
};
}
