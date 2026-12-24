// card.hpp and frame.hpp use this file to map shot locations to target panels and score groups.
// It uses math.hpp to share vector operations, bounds and intersection tests.
#pragma once
#include "math.hpp"
#include <cstdint>
#include <array>

namespace top::range {
struct Score {
    static constexpr int maxShots=80;
    static constexpr float half=.42f, inner=.095f, middle=.22f, outer=.32f;
    static constexpr Vec centre(int id) {
        return {id%2 ? 3.1f : -3.1f,1.56f,id<2 ? -10.5f : -25.5f};
    }
    static int panelAt(Vec at) {
        for (int i=0;i<4;++i) {
            Vec d=at-centre(i);
            if (std::abs(d.x)<=half+.0001f && std::abs(d.y)<=half+.0001f &&
                std::abs(std::abs(d.z)-.0325f)<.0001f) return i;
        }
        return -1;
    }
    static int points(float radius) {
        return radius<=inner ? 10 : radius<=middle ? 7 : radius<=outer ? 4 : 1;
    }
    std::array<Vec,maxShots> hits{};
    std::array<int,4> counts{},scores{};
    int count{},total{};
    bool operator==(const Score&) const = default;
    void record(Vec at) {
        int id=panelAt(at);
        if (id<0 || count==maxShots) return;
        Vec d=at-centre(id);
        int value=points(std::sqrt(length2(d.x,d.y)));
        hits[count++]=at;
        ++counts[id];
        scores[id]+=value;
        total+=value;
    }
};
} // namespace top::range
