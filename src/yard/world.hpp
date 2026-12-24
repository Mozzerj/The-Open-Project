// view.hpp uses this file to advance the early yard movement experiment.
// It uses fixed_step.hpp to turn elapsed wall time into bounded simulation work.
#pragma once

#include "../fixed_step.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace top::yard {
// Isolated input and collision fixture. One drawing unit is 5 cm.
struct Point { int x, y; };
struct Box { int x, y, w, h; };
constexpr int width = 960, height = 600;
constexpr Box bounds{44, 92, 872, 456};
constexpr std::array<Box, 10> obstacles{{
    {84, 128, 124, 56}, {84, 190, 124, 56}, {270, 270, 66, 148},
    {394, 190, 128, 60}, {394, 255, 128, 60}, {440, 435, 152, 62},
    {638, 144, 64, 148}, {728, 352, 134, 60}, {728, 418, 134, 60},
    {92, 478, 133, 42}
}};
constexpr std::array<Point, 3> targets{{{164, 315}, {579, 137}, {826, 264}}};
constexpr auto interval = std::chrono::milliseconds(10);
enum Key : unsigned { up = 1, down = 2, left = 4, right = 8, reset = 16 };
constexpr int scale = 1000, radius = 8;

struct State {
    int x = 164 * scale, y = 424 * scale;
    int vx = 0, vy = 0, dx = 0, dy = -1;
    unsigned reached = 0, stride = 0;
    bool operator==(const State&) const = default;
};

inline bool clear(int x, int y) {
    if (x < (bounds.x + radius) * scale || x > (bounds.x + bounds.w - radius) * scale ||
        y < (bounds.y + radius) * scale || y > (bounds.y + bounds.h - radius) * scale)
        return false;
    for (auto b : obstacles) {
        const auto dx = x - std::clamp(x, b.x * scale, (b.x + b.w) * scale);
        const auto dy = y - std::clamp(y, b.y * scale, (b.y + b.h) * scale);
        if (std::int64_t{dx} * dx + std::int64_t{dy} * dy < radius * radius * scale * scale)
            return false;
    }
    return true;
}

inline bool advance(State& s, unsigned keys) {
    if (keys > 31) return false;
    if (keys & reset) {
        s = State{};
        return true;
    }
    int dx = int(bool(keys & right)) - int(bool(keys & left));
    int dy = int(bool(keys & down)) - int(bool(keys & up));
    if (dx || dy) {
        s.dx = dx;
        s.dy = dy;
    }
    const int speed = dx && dy ? 566 : 800;
    s.vx += std::clamp(dx * speed - s.vx, -64, 64);
    s.vy += std::clamp(dy * speed - s.vy, -64, 64);
    if (clear(s.x + s.vx, s.y)) s.x += s.vx;
    else s.vx = 0;
    if (clear(s.x, s.y + s.vy)) s.y += s.vy;
    else s.vy = 0;
    s.stride += std::abs(s.vx) + std::abs(s.vy);
    if (s.reached < targets.size()) {
        const auto target = targets[s.reached];
        const auto x = s.x - target.x * scale, y = s.y - target.y * scale;
        if (std::int64_t{x} * x + std::int64_t{y} * y <= 20 * 20 * scale * scale)
            ++s.reached;
    }
    return true;
}

// Record consecutive input runs only, never OS keystrokes or wall-clock timestamps.
struct InputRun { unsigned keys; std::int64_t ticks; };
inline bool replay(std::span<const InputRun> runs, const State& expected, std::int64_t ticks,
                   std::span<const State> checkpoints = {}) {
    if (!checkpoints.empty() && checkpoints.size() != runs.size()) return false;
    std::size_t index = 0;
    State simulated;
    for (auto run : runs) {
        if (run.ticks <= 0 || run.ticks > ticks) return false;
        for (std::int64_t i = 0; i < run.ticks; ++i)
            if (!advance(simulated, run.keys)) return false;
        if (!checkpoints.empty() && simulated != checkpoints[index++]) return false;
        ticks -= run.ticks;
    }
    return ticks == 0 && simulated == expected;
}

class Session {
    FixedStep clock_{interval, 4};
    State state_;
    std::vector<InputRun> tape_;
    std::vector<State> checkpoints_;
public:
    Session() { clock_.start(); }
    bool pump(std::chrono::nanoseconds elapsed, unsigned keys) {
        return clock_.pump(elapsed, [&](auto) {
            if (!advance(state_, keys)) return false;
            if (!tape_.empty() && tape_.back().keys == keys) ++tape_.back().ticks;
            else {
                tape_.push_back({keys, 1});
                checkpoints_.push_back({});
            }
            checkpoints_.back() = state_;
            return true;
        });
    }
    const State& state() const { return state_; }
    auto ticks() const { return clock_.completed(); }
    bool finish() { return clock_.stop() && replay(tape_, state_, ticks(), checkpoints_); }
};
} // namespace top::yard
