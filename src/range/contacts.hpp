// simulation.hpp uses this file to record ordered impacts and distinguish resets during replay.
// It uses contact_view.hpp to expose immutable impact events and track each consumer's progress.
#pragma once
#include "contact_view.hpp"
#include "../engine/core/memory.hpp"

namespace top::range {
class Contacts {
    friend struct StateArchive;
    std::uint64_t stream=next_world();
    std::uint64_t resets{};
public:
    // Compact in blocks so a reader still receives a single contiguous span.
    // Keep at least half the window after each compaction.
    static constexpr std::size_t limit=4096;
    std::uint64_t first{};
    std::uint64_t total() const {return first+entries.size();}
    std::uint64_t epoch() const {return resets;}
    AirState air;
    // Derived once per exposure step. The vehicle archive already owns fire.
    struct HeatSource { Vec p; float intensity; };
    std::vector<HeatSource> hotParts;
    BufferUsage memory;
    std::vector<Impact> entries;
    std::int64_t tick{};
    Contacts()=default;
    Contacts(const Contacts&)=delete;
    Contacts& operator=(const Contacts&)=delete;
    ContactView view() const { return {entries,tick,stream,first,&air}; }
    // Runtime identities differ in a replay. Reset history must still match.
    bool operator==(const Contacts& other) const {
        return first==other.first && resets==other.resets && tick==other.tick && entries==other.entries && air==other.air;
    }
    void reset() {
        stream=next_world();
        first=0;
        entries.clear();
        air={};
        hotParts.clear();
        memory.live=0;
        tick=0;
        ++resets;
    }
    void add(Vec at,Surface surface,PersistentId soldierId=0,Vec incident={},Vec normal={},ContactFace face={}) {
        append({at,surface,soldierId,tick,incident,normal,face});
    }
    void append(Impact hit) {
        if(total()==UINT64_MAX) throw std::overflow_error("Impact sequence exhausted");
        if(entries.size()==limit) {
            entries.erase(entries.begin(),entries.begin()+limit/2);
            first+=limit/2;
        }
        entries.push_back(hit);
        memory.observe(entries.size()*sizeof(Impact),entries.capacity()*sizeof(Impact));
    }
};
} // namespace top::range
