// The suite uses these deterministic checks for timing and stage failures.
// The step clock and job barriers receive synthetic delays and faults.
#include "../src/fixed_step.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace std::chrono_literals;
using top::FixedStep;

#define CHECK(test) do { if (!(test)) { std::cerr << "failed: " #test "\n"; return 1; } } while (false)

int main() {
    for (auto interval : {0ns, -1ns, 1ns}) {
        try {
            FixedStep invalid(interval, interval == 1ns ? 0 : 1);
            return 1;
        } catch (const std::invalid_argument&) {}
    }
    FixedStep clock(10ms, 3);
    int calls = 0;
    auto tick = [&](auto index) { return index == calls++; };
    CHECK(!clock.pump(10ms, tick));
    CHECK(clock.start());
    CHECK(!clock.start());
    CHECK(!clock.pump(-1ns, tick));
    CHECK(clock.pump(9ms, tick));
    CHECK(calls == 0);
    CHECK(clock.pump(96ms, tick));
    CHECK(calls == 3 && clock.pending() == 75ms);
    CHECK(!clock.pump(std::chrono::nanoseconds::max(), tick));
    CHECK(clock.pending() == 75ms);
    CHECK(clock.pump(0ns, tick) && calls == 6);
    CHECK(clock.pump(0ns, tick) && calls == 9);
    CHECK(clock.pump(0ns, tick) && calls == 10 && clock.pending() == 5ms);
    CHECK(clock.pump(5ms, tick) && calls == 11);
    CHECK(clock.stop() && !clock.stop());
    CHECK(!clock.pump(10ms, tick) && !clock.start());
    CHECK(clock.completed() == 11);

    FixedStep failed(1ms, 4);
    CHECK(failed.start());
    CHECK(!failed.pump(4ms, [](auto index) { return index != 2; }));
    CHECK(failed.faulted() && failed.completed() == 2);
    CHECK(!failed.pump(0ms, tick) && !failed.start());

    FixedStep throwing(1ms, 1);
    CHECK(throwing.start());
    try {
        throwing.pump(1ms, [&](auto) -> bool {
            if (throwing.stop() || throwing.pump(1ms, tick))
                return true;
            throw std::runtime_error("fixture");
        });
        return 1;
    } catch (const std::runtime_error&) {}
    CHECK(throwing.faulted() && throwing.completed() == 0);
    std::cout << "PASS fixed-step lifecycle, backlog, overflow and faults\n";
}
