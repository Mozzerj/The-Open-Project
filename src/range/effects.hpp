#pragma once
#include "world.hpp"
#include <array>
#include <cstdint>

namespace top::range {
// One contact per non-penetrating round. The range starts with 80 rounds
// and clears this history on reset. No per-frame copies into the input tape.
enum class Effect { dust,steel,body,blast };
constexpr int blastPlate=12,steelPlate=13;
struct Impact {
    Vec point{};
    Effect type{};
    int soldierId{};
    std::int64_t born{};
    bool operator==(const Impact&) const = default;
};
struct Effects {
    std::array<Impact,80> entries{};
    int count{};
    std::int64_t tick{};
    bool operator==(const Effects&) const = default;
    void add(Vec p,Effect type,int id=0) {
        if(count==int(entries.size())) return;
        entries[count++]={p,type,id,tick};
    }
    float age(const Impact& e) const { return (tick-e.born)*.01f; }
    const Impact* begin() const { return entries.data(); }
    const Impact* end() const { return begin()+count; }
};
} // namespace top::range
