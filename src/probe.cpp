// tests/check.py and the measurement scripts use this file to compare fixed-step work against deterministic reference totals.
// It uses fixed_step.hpp to turn elapsed wall time into bounded simulation work.
// Original, synthetic fixed-step workload. No game rules or rendering dependencies.
#include "fixed_step.hpp"
#include "peak_memory.hpp"
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace {
constexpr int slots = 264;
constexpr int steps = 6000;
struct Actor {
    int position = 0;
    int updates = 0;
    bool operator==(const Actor&) const = default;
};
using World = std::array<Actor, slots>;

void advance(World& world, int tick, int count) {
    for (int i = 0; i < count; ++i) {
        world[i].position += 1 + (i + tick) % 5;
        ++world[i].updates;
    }
}

// Presentation consumes a read-only snapshot. The observer cannot affect advance().
int visible(const World& world, int observer) {
    int count = 0;
    for (const auto& actor : world) {
        if (actor.position >= observer && actor.position < observer + 1000)
            ++count;
    }
    return count;
}

bool valid(const World& world, int completed) {
    // Each full cycle contributes 1 + 2 + 3 + 4 + 5 in some order.
    for (int i = 0; i < slots; ++i) {
        int expected = i * 10 + 15 * (completed / 5);
        for (int j = 0; j < completed % 5; ++j)
            expected += 1 + (i + j) % 5;
        if (world[i].updates != completed || world[i].position != expected)
            return false;
    }
    return true;
}

struct Result {
    World world{};
    std::int64_t observations = 0;
    std::int64_t elapsed_us = 0;
};

bool run(Result& result, int observer, bool omit, bool stall) {
    for (int i = 0; i < slots; ++i)
        result.world[i].position = i * 10;
    // Fixture timing only. No shipping simulation frequency is assumed.
    constexpr auto interval = std::chrono::milliseconds(10);
    top::FixedStep clock(interval, 4);
    if (!clock.start())
        return false;
    const auto start = std::chrono::steady_clock::now();
    auto update = [&](std::int64_t index) {
        const int tick = static_cast<int>(index);
        const int count = omit && tick == steps / 2 ? slots - 1 : slots;
        advance(result.world, tick, count);
        result.observations += visible(result.world, observer);
        if (!valid(result.world, tick + 1)) {
            std::cerr << "work mismatch at tick " << tick + 1 << '\n';
            return false;
        }
        return true;
    };
    int supplied = 0;
    while (supplied < steps) {
        const int batch = stall && supplied == steps / 2 ? 37 : 1;
        if (!clock.pump(interval * batch, update))
            return false;
        supplied += batch;
    }
    if (clock.completed() != steps || clock.pending().count() != 0 || !clock.stop())
        return false;
    result.elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start).count();
    return true;
}
} // namespace

int main(int argc, char** argv) {
    const bool omit = argc == 2 && std::string_view(argv[1]) == "--omit-one";
    const bool stall = argc == 2 && std::string_view(argv[1]) == "--stall";
    if (argc != 1 && !omit && !stall) {
        std::cerr << "usage: probe [--omit-one|--stall]\n";
        return 2;
    }
    Result near_view, far_view;
    if (!run(near_view, 0, false, false) || !run(far_view, 100000, omit, stall))
        return 1;
    if (near_view.world != far_view.world || near_view.observations <= 0 ||
        far_view.observations != 0) {
        std::cerr << "observer contract failed\n";
        return 1;
    }
    const auto peak = top::peak_resident_bytes();
    if (!peak) {
        std::cerr << "peak memory unavailable\n";
        return 3;
    }
    std::cout << "PASS updates_per_run=" << slots * steps
              << " world_bytes=" << sizeof(World)
              << " near_samples=" << near_view.observations
              << " far_samples=" << far_view.observations
              << " peak_bytes=" << peak
              << " near_us=" << near_view.elapsed_us
              << " far_us=" << far_view.elapsed_us << '\n';
}
