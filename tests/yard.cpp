// The regression suite keeps this small collision and replay reference.
// It drives the yard world through a repeatable movement sequence.
#include "../src/yard/view.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace top::yard;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

int main() {
    State player;
    CHECK(!advance(player, 32) && player == State{});
    CHECK(advance(player, up | down | left | right) && player == State{});
    for (int i = 0; i < 400; ++i) CHECK(advance(player, up));
    CHECK(player.y >= 254 * scale && player.y < 255 * scale && player.reached == 1);
    for (int i = 0; i < 400; ++i) CHECK(advance(player, left));
    CHECK(player.x >= 52 * scale && player.x < 53 * scale);
    CHECK(advance(player, reset) && player == State{});
    // Stop between legs to account for acceleration and braking.
    std::vector<InputRun> route{{up,136},{0,15},{right,105},{0,15},{up,222},{0,15},
                                {right,414},{0,15},{down,236},{0,15},{right,309},{0,15},{up,78},{0,15}};
    for (auto run : route)
        for (int i = 0; i < run.ticks; ++i) {
            CHECK(advance(player, run.keys) && clear(player.x, player.y));
        }
    CHECK(player.reached == targets.size());
    Session live;
    View view;
    std::int64_t ticks = 0;
    const auto start = view.draw(live.state(), 0).pixels;
    for (auto run : route) {
        for (auto remaining = run.ticks; remaining > 0;) {
            const auto batch = std::min<std::int64_t>(remaining, 4);
            CHECK(live.pump(interval * batch, run.keys));
            ticks += batch;
            remaining -= batch;
            const auto before = live.state();
            view.draw(live.state(), live.ticks());
            CHECK(before == live.state());
        }
    }
    CHECK(live.state() == player && live.ticks() == ticks);
    CHECK(start != view.draw(live.state(), ticks).pixels);
    CHECK(replay(route, player, ticks) && !replay(route, player, ticks+1));
    CHECK(!replay(route, State{}, ticks));
    CHECK(live.pump(interval, reset) && live.state() == State{});
    CHECK(start == view.draw(live.state(), 0).pixels);
    // Reset can hide earlier divergence from final-state-only comparisons.
    const std::vector<InputRun> reset_run{{right, 25}, {reset, 1}};
    const std::vector<State> wrong(2);
    CHECK(!replay(reset_run, State{}, 26, wrong));
    CHECK(live.finish() && !live.pump(interval, up));
    std::cout << "PASS yard route, collision, bounds, reset and replay\n";
}
