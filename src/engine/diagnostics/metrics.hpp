// Windows entry points and verification tests select a capture policy at launch.
// Keep this independent of gameplay and allow the player overlay to change without opening files.
#pragma once

namespace top::range {
enum class Capture { play, overlay, diagnostic, benchmark };
constexpr Capture interactiveCapture(bool player,bool overlay) {
    return !player ? Capture::diagnostic : overlay ? Capture::overlay : Capture::play;
}
constexpr bool writesCsv(Capture mode) {
    return mode==Capture::diagnostic || mode==Capture::benchmark;
}
}

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace top::range {
// Exit summaries cover the complete interactive diagnostic in 0.1 ms bins.
// A negative result explicitly marks an unavailable or overflow percentile.
struct FrameHistory {
    std::array<std::uint32_t,10001> bins{};
    std::uint64_t count{};
    void add(double ms) {
        if(ms<=0 || !std::isfinite(ms)) return;
        ++count;
        if(ms<=1000) ++bins[std::size_t(std::ceil(ms*10))];
    }
    double percentile(double fraction) const {
        if(!count) return -1;
        auto rank=std::uint64_t(std::ceil(fraction*double(count)));
        for(std::size_t i=0;i<bins.size();++i) {
            if(rank<=bins[i]) return double(i)/10;
            rank-=bins[i];
        }
        return -1;
    }
};
}
