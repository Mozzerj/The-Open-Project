// The test runner checks stable identity and worker equivalence here.
// Entity storage and batch publication are exercised together so stale updates are visible.
#include "../src/entities.hpp"
#include "../src/changes.hpp"
#include <memory>
#include "../src/fixed_step.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace std::chrono_literals;
using Store = top::Entities<int>;
using Clock = std::chrono::steady_clock;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void lifecycle() {
    Store a(3), b(1);
    CHECK(!a.create(0, 0));
    auto x = a.create(91, 1).value();
    CHECK(!a.create(91, 2));
    auto y = a.create(52, 2).value();
    auto z = a.create(40, 3).value();
    CHECK(!a.create(55, 4));
    CHECK(a.erase(y) && !a.erase(y) && !a.resolve(52));
    CHECK(a.get(z)->value == 3 && a.dirty().size() == 2);
    auto replacement = a.create(55, 4).value();
    CHECK(y.slot == replacement.slot && y.generation != replacement.generation);
    CHECK(!a.set(y, 100) && !a.get(y) && !a.erase(y));
    CHECK(a.get(replacement)->value == 4);
    CHECK(a.erase(x) && a.erase(z) && a.erase(replacement));
    CHECK(a.rows().empty() && a.dirty().empty());
    auto restored = b.create(91, 1).value();
    CHECK(!b.get(x) && b.resolve(91) == restored);
    CHECK(!a.get({x.world, 999, 1}));
    CHECK(!b.grow(4,3) && !b.create(92,2) && b.get(restored));
    CHECK(b.grow(4,4));
    auto aux=b.bind(top::componentKey(top::Domain::vehicle,0)).value();
    CHECK(!b.get(aux) && b.identity(aux) && b.get(restored));
    CHECK(b.erase(aux) && !b.identity(aux));
    auto fresh=b.create(92,2).value();
    CHECK(!b.get(aux) && b.get(fresh)->value==2);
    top::WorkerBudget reserve(SIZE_MAX);
    top::Batch inlineOnly(1,2);
    CHECK(inlineOnly.run(2,[](auto){return true;}).success);
    CHECK(!inlineOnly.run(2,[](auto i){return i==0;}).success);
}

void failures() {
    top::Batch pool(3, 256);
    CHECK(!pool.run(257, [](auto) { return true; }).accepted);
    CHECK(pool.run(0, [](auto) { return false; }).success);
    CHECK(pool.run(1, [&](auto) {
        return !pool.run(1, [](auto) { return true; }).accepted;
    }).success);
    auto failed = pool.run(256, [](auto i) { return i != 17; });
    CHECK(failed.accepted && !failed.success && failed.completed < 256);
    auto error = pool.run(1, [](auto) -> bool { throw std::runtime_error("fixture"); });
    CHECK(error.accepted && !error.success && error.completed == 0);
    CHECK(pool.run(256, [](auto) { return true; }).completed == 256);
}

constexpr std::size_t size = 4096;
constexpr int ticks = 100;
using Value = std::uint64_t;
Value derive(std::size_t id, int value) {
    Value result = id + static_cast<Value>(value);
    for (std::size_t i = 0; i <= id % 19; ++i)
        result = result * 33 + i;
    return result;
}

Value compare(int workers, std::size_t changes) {
    Store store(size);
    auto pool = workers ? std::make_unique<top::Batch>(workers, size) : nullptr;
    top::FixedStep clock(10ms, 4);
    std::vector<top::Handle> handles(size);
    std::vector<int> reference(size);
    std::vector<Value> published(size), expected(size), scratch(size);
    for (std::size_t i = 0; i < size; ++i)
        handles[i] = store.create(i + 1, 0).value();
    std::size_t updates = 0;
    Clock::duration full{}, indexed{};
    CHECK(clock.start());
    for (int frame = 0; frame < ticks; ++frame) {
        CHECK(clock.pump(10ms, [&](std::int64_t tick) {
            for (std::size_t j = 0; j < changes; ++j) {
                auto i = (j * 53 + tick * 37) % size;
                if (j == 0 && tick % 7 == 0) {
                    const auto stale = handles[i];
                    CHECK(store.erase(stale));
                    handles[i] = store.create(i + 1, 0).value();
                    CHECK(!store.set(stale, -1));
                }
                CHECK(store.set(handles[i], -1));
                CHECK(store.set(handles[i], ++reference[i]));
            }
            const auto dirty = store.dirty();
            CHECK(dirty.size() == (tick == 0 ? size : changes));
            auto start = Clock::now();
            for (std::size_t i = 0; i < size; ++i)
                expected[i] = derive(i + 1, reference[i]);
            full += Clock::now() - start;

            auto execute = [&](bool fail) {
                return top::publish_changes(store, std::span<Value>(scratch),
                    [&](const Store::Row& row, Value& output) {
                        if (fail && row.id == 6)
                            return false;
                        output = derive(row.id, row.value);
                        return true;
                    },
                    [&](const Store::Row& row, const Value& output) noexcept {
                        published[row.id - 1] = output;
                    }, pool.get());
            };
            if (tick == 0) {
                scratch.pop_back();
                CHECK(!execute(false).accepted);
                scratch.resize(size);
                CHECK(!execute(true).success);
                CHECK(store.dirty().size() == size);
                CHECK(published == std::vector<Value>(size));
            }
            start = Clock::now();
            auto result = execute(false);
            CHECK(result.success && result.completed == dirty.size());
            indexed += Clock::now() - start;
            updates += result.completed;
            CHECK(store.dirty().empty() && published == expected);
            return true;
        }));
    }
    CHECK(clock.completed() == ticks && clock.stop());
    CHECK(updates == size + changes * (ticks - 1));
    Value checksum = 0;
    for (auto v : published)
        checksum = checksum * 31 + v;
    using std::chrono::duration_cast;
    using std::chrono::microseconds;
    std::cout << "workers=" << workers << " changes=" << changes << " updates=" << updates
              << " full_us=" << duration_cast<microseconds>(full).count()
              << " indexed_us=" << duration_cast<microseconds>(indexed).count()
              << " checksum=" << checksum << '\n';
    return checksum;
}

int main() {
    lifecycle();
    failures();
    for (auto changes : {0, 41, 1024, 4096}) {
        const auto single = compare(0, changes);
        CHECK(compare(1, changes) == single);
        CHECK(compare(4, changes) == single);
    }
    std::cout << "PASS identity, sparse publication and worker equivalence\n";
}
