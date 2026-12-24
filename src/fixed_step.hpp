// probe.cpp and session.hpp use this file to turn elapsed wall time into bounded simulation work.
// It uses integer time units to avoid accumulating rounding error.
#pragma once

#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace top {
// Single owner, one session per clock. Only successful callbacks commit time.
// On failure discard the session: a callback may have partially mutated its world.
class FixedStep {
    using Duration = std::chrono::nanoseconds;
    enum class State { ready, running, ticking, stopped, failed };

    Duration interval_;
    int limit_;
    Duration pending_{};
    std::int64_t completed_ = 0;
    State state_ = State::ready;

public:
    FixedStep(Duration interval, int max_steps) : interval_(interval), limit_(max_steps) {
        if (interval <= Duration::zero() || max_steps < 1)
            throw std::invalid_argument("positive interval and step limit required");
    }
    FixedStep(const FixedStep&) = delete;
    FixedStep& operator=(const FixedStep&) = delete;

    bool start() noexcept {
        if (state_ != State::ready)
            return false;
        state_ = State::running;
        return true;
    }

    bool stop() noexcept {
        if (state_ != State::running)
            return false;
        state_ = State::stopped;
        return true;
    }

    // A zero elapsed duration drains existing work. Invalid input is retryable.
    template<class Tick>
    bool pump(Duration elapsed, Tick&& tick) {
        if (state_ != State::running || elapsed < Duration::zero() ||
            elapsed > Duration::max() - pending_)
            return false;
        pending_ += elapsed;
        for (int i = 0; i < limit_ && pending_ >= interval_; ++i) {
            state_ = State::ticking;
            try {
                if (completed_ == std::numeric_limits<std::int64_t>::max() ||
                    !tick(completed_)) {
                    state_ = State::failed;
                    return false;
                }
            } catch (...) {
                state_ = State::failed;
                throw;
            }
            ++completed_;
            pending_ -= interval_;
            state_ = State::running;
        }
        return true;
    }

    Duration pending() const noexcept { return pending_; }
    std::int64_t completed() const noexcept { return completed_; }
    bool faulted() const noexcept { return state_ == State::failed; }
};
} // namespace top
