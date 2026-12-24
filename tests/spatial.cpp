// The suite and profiling tools use this to compare spatial query strategies.
// It checks indexed results against reference work before reporting timing and capacity.
#include "../src/peak_memory.hpp"
#include "../src/spatial.hpp"
#include <string_view>
#include "../src/stages.hpp"
#include <array>
#include <chrono>
#include <iostream>
#include <random>
#include <set>

using namespace top;
using Store = Entities<Point>;
using Hits = std::vector<std::size_t>;
using Clock = std::chrono::steady_clock;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void boundaries() {
    Store store(32);
    try {
        Spatial invalid(store, 0);
        CHECK(false);
    } catch (const std::invalid_argument&) {}
    Hits hits{77};
    Spatial(store, 1).query({}, 0, hits);
    CHECK(hits.empty());
    auto a = store.create(9, {-4, 3, 0}).value();
    auto b = store.create(2, {-4, 3, 0}).value();
    CHECK(store.create(3, {-4, 4, 0}));
    CHECK(store.create(10, {-4, 3, -1}));
    Spatial frozen(store, 16);
    frozen.query({}, 5, hits);
    CHECK(hits == Hits({1, 0}));
    frozen.query({-4, 3, 0}, 0, hits);
    CHECK(hits == Hits({1, 0}));
    CHECK(store.erase(a) && store.set(b, {1, 100, 1}));
    auto c = store.create(4, {0, 0, 5}).value();
    CHECK(c.slot == a.slot && !store.get(frozen.rows()[0].handle));
    frozen.query({}, 5, hits);
    CHECK(hits == Hits({1, 0}));
    Spatial moved(store, 16);
    moved.query({}, 5, hits);
    CHECK(hits.size() == 1 && moved.rows()[hits[0]].handle == c);

    constexpr auto lo = INT64_MIN, hi = INT64_MAX;
    CHECK(!within({lo, 0, 0}, {hi, 0, 0}, UINT32_MAX));
    CHECK(within({}, {UINT32_MAX, 0, 0}, UINT32_MAX));
    CHECK(!within({}, {UINT32_MAX, 1, 0}, UINT32_MAX));
    CHECK(store.create(20, {hi, 0, hi}));
    CHECK(store.create(21, {lo, 0, lo}));
    Spatial limits(store, 1);
    for (auto edge : {lo, hi}) {
        limits.query({edge, 0, edge}, 1, hits);
        CHECK(hits.size() == 1 && limits.rows()[hits[0]].value.x == edge);
    }
    limits.query({}, UINT32_MAX, hits);
    std::vector<PersistentId> ids;
    for (auto i : hits) ids.push_back(limits.rows()[i].id);
    CHECK(ids == std::vector<PersistentId>({2, 3, 4, 10}));
}

void barriers() {
    Batch pool(4, 256);
    std::array<int, 256> values{};
    std::array stages{
        Stage{256, [&](auto i) { values[i] = 1; return i != 10; }},
        Stage{256, [&](auto i) { values[i] = 2; return true; }}
    };
    for (auto p : {static_cast<Batch*>(nullptr), &pool}) {
        values.fill(0);
        auto failure = run_stages(stages, p);
        CHECK(!failure.last.success && failure.finished_stages == 0);
        CHECK(std::count(values.begin(), values.end(), 2) == 0);
    }
    stages[0].item = [&](auto i) { values[i] = 1; return true; };
    stages[1].count = 257;
    for (int n = 0; n < 100; ++n) {
        auto rejected = run_stages(stages, &pool);
        CHECK(!rejected.last.accepted && rejected.finished_stages == 1);
    }
    stages[1].count = 256;
    CHECK(run_stages(stages, &pool).finished_stages == 2);
    CHECK(std::count(values.begin(), values.end(), 2) == 256);
}

// Independent oracle for the small, bounded coordinates of the generated scenes.
void scan(std::span<const Store::Row> rows, Point origin, std::int64_t radius, Hits& hits) {
    hits.clear();
    for (std::size_t j = 0; j < rows.size(); ++j) {
        auto p = rows[j].value;
        auto dx = p.x - origin.x, dy = p.y - origin.y, dz = p.z - origin.z;
        if (dx * dx + dy * dy + dz * dz <= radius * radius)
            hits.push_back(j);
    }
    std::sort(hits.begin(), hits.end(), [&](auto a, auto b) { return rows[a].id < rows[b].id; });
}

using Lists = std::vector<Hits>;
using Scores = std::vector<std::uint64_t>;

// Depends on ALL queries being complete, including those owned by other workers.
std::uint64_t score(const Lists& lists, std::size_t i) {
    std::uint64_t sum = 0;
    for (auto neighbour : lists[i])
        sum += lists[neighbour].size();
    return sum;
}

auto micros(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
}

void scene(const Store& store, Batch& pool, int frame) {
    const auto count = store.rows().size();
    const std::uint32_t radius = 120;
    auto start = Clock::now();
    Spatial index(store, 96);
    const auto build_us = micros(start);
    auto rows = index.rows();
    CHECK(rows.size() == count);
    for (std::size_t i = 0; i < count; ++i) {
        CHECK(rows[i].handle == store.rows()[i].handle);
        CHECK(rows[i].value == store.rows()[i].value);
        CHECK(rows[i].id == store.rows()[i].id);
    }
    Lists expected(count);
    Scores reference(count);
    start = Clock::now();
    for (std::size_t i = 0; i < count; ++i)
        scan(store.rows(), store.rows()[i].value, radius, expected[i]);
    for (std::size_t i = 0; i < count; ++i)
        reference[i] = score(expected, i);
    auto full_us = micros(start);

    for (auto workers : {static_cast<Batch*>(nullptr), &pool}) {
        Lists actual(count);
        Scores results(count);
        std::vector<std::thread::id> owners(count);
        std::array stages{
            Stage{count, [&](auto i) {
                owners[i] = std::this_thread::get_id();
                index.query(rows[i].value, radius, actual[i]);
                return true;
            }},
            Stage{count, [&](auto i) {
                results[i] = score(actual, i);
                return true;
            }}
        };
        start = Clock::now();
        auto status = run_stages(stages, workers);
        auto indexed_us = micros(start);
        CHECK(status.finished_stages == 2 && status.last.completed == count);
        CHECK(actual == expected && results == reference);
        std::set<std::thread::id> used(owners.begin(), owners.end());
        CHECK(!used.contains(std::thread::id{}));
        std::size_t hits = 0;
        std::uint64_t checksum = 0;
        for (std::size_t i = 0; i < count; ++i) {
            hits += actual[i].size();
            checksum = checksum * 31 + results[i];
        }
        std::cout << "frame=" << frame << " workers=" << (workers ? 4 : 0)
                  << " query_threads=" << used.size() << " hits=" << hits
                  << " checksum=" << checksum << " build_us=" << build_us
                  << " full_us=" << full_us << " indexed_us=" << indexed_us << '\n';
    }
}

void buffer_limits() {
    // A modest change can keep a reusable list, but a large drop releases it.
    Store small_store(32);
    for (int i = 0; i < 24; ++i)
        CHECK(small_store.create(i + 1, {}));
    Spatial snapshot(small_store, 96);
    Hits hits;
    hits.reserve(128);
    const auto initial = hits.capacity();
    snapshot.query({}, 0, hits);
    CHECK(hits.size() == 24);
    if (initial <= 256)
        CHECK(hits.capacity() == initial);
    snapshot.query({1, 0, 0}, 0, hits);
    CHECK(hits.empty() && hits.capacity() < initial);

    // High row counts must not multiply the exemption by every entity.
    Store large(8192);
    for (int i = 0; i < 8192; ++i)
        CHECK(large.create(i + 1, {i < 24 ? 0 : i, 0, 0}));
    hits.reserve(128);
    Spatial(large, 96).query({}, 0, hits);
    CHECK(hits.size() == 24 && hits.capacity() < 128);
}

void crowded_edges() {
    Store store(256);
    // Interleaved IDs in two dense cells and one sparse cell.
    for (std::size_t i = 0; i < 192; ++i)
        CHECK(store.create(192 - i, {static_cast<int>(i % 2) * 64,
                              static_cast<int>(i % 5), -1}));
    CHECK(store.create(193, {-1, 1, -1}));
    Spatial index(store, 64);
    Hits expected, actual;
    for (auto radius : {0, 32, 33, 64, 75, 128, 1}) {
        Point centre{32, 0, -1};
        scan(store.rows(), centre, radius, expected);
        index.query(centre, radius, actual);
        CHECK(actual == expected);
    }
    // A dense column spanning the entire signed range must never be included whole.
    Store tower(65);
    for (int i = 1; i <= 65; ++i)
        CHECK(tower.create(i, {0, i == 65 ? INT64_MIN : INT64_MAX, 0}));
    Spatial column(tower, 96);
    column.query({0, INT64_MAX, 0}, 0, actual);
    CHECK(actual.size() == 64 && actual.back() == 63);
}

void reuse(Store& store, Batch& pool) {
    const auto count = store.rows().size();
    Lists lists(count);
    Scores scores(count);
    const std::vector<Store::Row> original(store.rows().begin(), store.rows().end());
    std::vector<std::size_t> previous(count);
    for (int frame = 0; frame < 4; ++frame) {
        if (frame == 1 || frame == 3) {
            for (int i = 0; i < 1024; ++i) {
                const auto& row = original[i];
                CHECK(store.set(row.handle, frame == 1 ? Point{i % 32, 1, i / 32} : row.value));
            }
        }
        auto start = Clock::now();
        Spatial index(store, 96);
        auto rows = index.rows();
        std::array stages{
            Stage{count, [&](auto i) {
                index.query(rows[i].value, 120, lists[i]);
                return true;
            }},
            Stage{count, [&](auto i) {
                scores[i] = score(lists, i);
                return true;
            }}
        };
        CHECK(run_stages(stages, &pool).finished_stages == 2);
        const auto elapsed = micros(start);
        Hits reference;
        std::size_t hits = 0, capacity = 0, changed = 0;
        std::uint64_t checksum = 0;
        for (std::size_t i = 0; i < count; ++i) {
            scan(store.rows(), store.rows()[i].value, 120, reference);
            CHECK(lists[i] == reference);
            CHECK(scores[i] == score(lists, i));
            hits += lists[i].size();
            capacity += lists[i].capacity();
            changed += lists[i].capacity() != previous[i];
            previous[i] = lists[i].capacity();
            checksum = checksum * 31 + scores[i];
        }
        if (frame == 2)
            CHECK(changed == 0);
        auto peak = peak_resident_bytes();
        CHECK(peak > 0);
        std::cout << "frame=" << frame << " hits=" << hits << " checksum=" << checksum
                  << " elapsed_us=" << elapsed << " capacity_bytes=" << capacity * sizeof(std::size_t)
                  << " resized_lists=" << changed << " peak_bytes=" << peak << '\n';
    }
    std::cout << "PASS spatial reuse\n";
}

int main(int argc, char** argv) {

    constexpr std::size_t count = 4096;
    Store store(count);
    Batch pool(4, count);
    std::mt19937 random(20261223);
    for (std::size_t i = 0; i < count; ++i) {
        auto coord = [&]() { return static_cast<int>(random() % 4096) - 2048; };
        CHECK(store.create(1 + (i * 53) % count, {coord(), coord() / 16, coord()}));
    }
    if (argc == 2 && std::string_view(argv[1]) == "--reuse") {
        reuse(store, pool);
        return 0;
    }
    CHECK(argc == 1);
    boundaries();
    crowded_edges();
    buffer_limits();
    barriers();
    // Include non-entity origins, narrow cells, wide queries and negative seams.
    for (auto width : {1u, 7u, 96u, 4096u}) {
        Spatial index(store, width);
        Hits expected, actual;
        for (int i = -50; i <= 50; ++i) {
            Point origin{i * 17, -i, i * 41};
            auto radius = static_cast<std::uint32_t>((i + 50) * 7);
            scan(store.rows(), origin, radius, expected);
            index.query(origin, radius, actual);
            CHECK(actual == expected);
        }
    }
    scene(store, pool, 0);
    for (std::size_t i = 0; i < count; i += 3) {
        auto row = store.rows()[i];
        CHECK(store.set(row.handle, {row.value.x + 192, row.value.y - 80, row.value.z - 1}));
    }
    scene(store, pool, 1);
    for (std::size_t i = 0; i < 1024; ++i) {
        auto old = store.rows()[i].handle;
        CHECK(store.erase(old));
        CHECK(store.create(count + i + 1, {static_cast<int>(i % 32), 1, static_cast<int>(i / 32)}));
        CHECK(!store.get(old));
    }
    scene(store, pool, 2);
    std::cout << "PASS spatial equivalence and dependent stages\n";
}
