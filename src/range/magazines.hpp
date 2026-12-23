#pragma once
#include <array>

namespace top::range {
// The range has one cartridge type. Slots identify the same four
// magazines throughout a run, including when the well is empty.
struct Magazines {
    static constexpr int capacity=20, none=-1;
    std::array<int,4> rounds{capacity,capacity,capacity,capacity};
    int seated=0;
    bool operator==(const Magazines&) const = default;

    int loaded() const { return seated==none ? 0 : rounds[seated]; }
    int carried() const {
        int total=0;
        for(int count:rounds) total+=count;
        return total-loaded();
    }
    int replacement() const {
        int best=none;
        for(int i=0;i<int(rounds.size());++i)
            if(i!=seated && rounds[i]>loaded() && (best==none || rounds[i]>rounds[best]))
                best=i;
        return best;
    }
    bool feed() {
        if(!loaded()) return false;
        --rounds[seated];
        return true;
    }
};
} // namespace top::range
