// The regression runner checks sustained movement and collision here.
// It drives fixed inputs through the production movement code and compares outcomes.
#include "../src/fixed_step.hpp"
#include "../src/spatial.hpp"
#include "../src/stages.hpp"
#include <array>
#include <chrono>
#include <cstdlib>
#include <utility>
#include <iostream>
#include <memory_resource>
#include <string_view>

namespace {
using namespace top;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr int count = 768;
constexpr int period = 64;
constexpr int radius = 80;
constexpr int width = 96;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

// One resource per result vector. Each has a single writer during a batch.
struct Meter : std::pmr::memory_resource {
    std::size_t allocations{}, frees{}, live{};
    void* do_allocate(std::size_t bytes, std::size_t align) override {
        auto* p = std::pmr::new_delete_resource()->allocate(bytes, align);
        ++allocations;
        live += bytes;
        return p;
    }
    void do_deallocate(void* p, std::size_t bytes, std::size_t align) override {
        std::pmr::new_delete_resource()->deallocate(p, bytes, align);
        ++frees;
        live -= bytes;
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

// Four formations translate across negative and positive cells. Each contracts,
// splits into eight vertical layers, rejoins and spreads out again.
Point position(int i, int tick) {
    int phase = tick % period;
    int spacing = 2 + 4 * std::max(0, std::abs(phase - 32) - 16);
    int layer_gap = 12 * std::max(0, 12 - std::abs(phase - 32));
    int group = i / 192, local = i % 192;
    int base = (group % 2) * 2400 - 1200;
    int lane = (group / 2) * 2400 - 1200;
    return {base + (local % 6 - 3) * spacing + 13 * tick,
            (local / 24) * layer_gap,
            lane + ((local / 6) % 4 - 2) * spacing - 7 * tick};
}

int cell(std::int64_t x) {
    return static_cast<int>(x / width - (x % width < 0));
}

struct Sample {
    long long ns{};
    std::size_t hits{}, allocations{}, frees{}, bytes{}, crossings{};
    std::uint64_t checksum{};
};

void simulate(int cycles, bool report) {
    Entities<Point> world(count);
    std::array<Handle, count> handles;
    std::array<Point, count> positions;
    std::vector<Meter> meters(count);
    std::vector<std::pmr::vector<std::size_t>> lists;
    lists.reserve(count);
    for (int i = 0; i < count; ++i) {
        positions[i] = position(i, 0);
        handles[i] = world.create(count - i, positions[i]).value();
        lists.emplace_back(&meters[i]);
    }
    Batch pool(4, count);
    FixedStep clock(10ms, 4);
    CHECK(clock.start());
    std::vector<Sample> samples(cycles * period);
    std::array<std::uint64_t, count> totals{};
    std::array<std::size_t, count> sizes{};
    auto step = [&](std::int64_t number) {
        const int tick = static_cast<int>(number);
        auto& sample = samples[tick];
        const auto start = Clock::now();
        for (int i = 0; i < count; ++i) {
            auto p = position(i, tick);
            sample.crossings += cell(p.x) != cell(positions[i].x) || cell(p.z) != cell(positions[i].z);
            positions[i] = p;
            CHECK(world.set(handles[i], p));
        }
        {
            Spatial snapshot(world, width);
            std::array stages{
                Stage{count, [&](auto i) {
                    snapshot.query(snapshot.rows()[i].value, radius, lists[i]);
                    return true;
                }},
                Stage{count, [&](auto i) {
                    std::uint64_t total = 0;
                    for (auto j : lists[i])
                        total += lists[j].size();
                    totals[i] = total;
                    return true;
                }}
            };
            CHECK(run_stages(stages, &pool).finished_stages == stages.size());
        }
        CHECK(world.dirty().size() == count);
        world.acknowledge();
        sample.ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();

        // Independent small-coordinate oracle. Descending row = ascending ID.
        for (int i = 0; i < count; ++i) {
            const auto& list = lists[i];
            std::size_t n = 0;
            for (int j = count - 1; j >= 0; --j) {
                auto x = positions[i].x - positions[j].x;
                auto y = positions[i].y - positions[j].y;
                auto z = positions[i].z - positions[j].z;
                if (x*x + y*y + z*z <= radius*radius) {
                    CHECK(n < list.size() && list[n] == static_cast<std::size_t>(j));
                    ++n;
                }
            }
            CHECK(list.size() == n);
            sizes[i] = n;
            sample.hits += n;
            auto& meter = meters[i];
            CHECK(meter.live == list.capacity() * sizeof(std::size_t));
            sample.bytes += meter.live;
            sample.allocations += std::exchange(meter.allocations, 0);
            sample.frees += std::exchange(meter.frees, 0);
        }
        for (int i = 0; i < count; ++i) {
            std::uint64_t expected = 0;
            for (auto j : lists[i])
                expected += sizes[j];
            CHECK(expected == totals[i]);
            sample.checksum = sample.checksum * 31 + expected;
        }
        if (tick % period == 16) CHECK(sample.hits == count * 192);
        if (tick % period == 32) CHECK(sample.hits == count * 24);
        if (tick >= period) {
            CHECK(sample.hits == samples[tick - period].hits);
            CHECK(sample.checksum == samples[tick - period].checksum);
        }
        return true;
    };
    for (std::size_t tick = 0; tick < samples.size(); ++tick)
        CHECK(clock.pump(10ms, step));
    CHECK(clock.stop() && clock.completed() == cycles * period);
    lists.clear();
    for (const auto& meter : meters)
        CHECK(meter.live == 0);
    std::size_t crossings = 0;
    for (const auto& s : samples) {
        crossings += s.crossings;
        if (report)
            std::cout << s.ns << ',' << s.hits << ',' << s.allocations << ',' << s.frees
                      << ',' << s.bytes << ',' << s.crossings << ',' << s.checksum << '\n';
    }
    CHECK(crossings > count);
    std::cout << "PASS movement, altitude and allocation accounting\n";
}
} // namespace

int main(int argc, char** argv) {
    bool report = argc == 2 && std::string_view(argv[1]) == "--measure";
    if (argc != 1 && !report) return 2;
    simulate(report ? 7 : 2, report);
}
