#pragma once
#include "equipment.hpp"

namespace top::range {
// Ridge scenario data. Indices are stable across a diagnostic replay.
struct RangeStock {
    static constexpr Capabilities supply{0,240,true};
    static constexpr int rifle=17;
    static constexpr auto uniform=contentsOf(19),vest=contentsOf(20),pack=contentsOf(21);
    struct Entry { Item kind; Store slot; };
    static constexpr Entry stock[]{
        {Item::mag,{Store::well,rifle}},{Item::mag,vest},{Item::mag,vest},{Item::mag,vest},
        {Item::helmet,Store::head},{Item::goggles,Store::eyes},{Item::radio,Store::radio},
        {Item::compass,Store::compass},{Item::aid,uniform},{Item::water,pack},{Item::dressing,uniform},
        {Item::tools,Store::crate},{Item::water,Store::crate},{Item::aid,Store::crate},
        {Item::reflex,{Store::optic,rifle}},{Item::brake,pack},{Item::grip,pack},
        {Item::rifle,Store::primary},{Item::finder,Store::observer},
        {Item::uniform,Store::jacket},{Item::vest,Store::carrier},{Item::pack,Store::ruck},
        {Item::fieldUniform,Store::crate},{Item::fieldVest,Store::crate},{Item::fieldPack,Store::crate}
    };
    static void fill(std::vector<Magazine>& magazines) {
        int token=0;
        for(auto& m:magazines) {
            for(auto& cartridge:m.order) cartridge=std::uint8_t(++token);
            m.count=Magazine::capacity;
        }
    }
};
} // namespace top::range
