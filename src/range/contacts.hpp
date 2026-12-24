// simulation.hpp uses this file to record ordered impacts and distinguish resets during replay.
// It uses contact_view.hpp to expose immutable impact events and track each consumer's progress.
#pragma once
#include "contact_view.hpp"

namespace top::range {
class Contacts {
    std::uint64_t stream=next_world();
    std::uint64_t resets{};
public:
    std::vector<Impact> entries;
    std::int64_t tick{};
    Contacts()=default;
    Contacts(const Contacts&)=delete;
    Contacts& operator=(const Contacts&)=delete;
    ContactView view() const { return {entries,tick,stream}; }
    // Runtime identities differ in a replay. Reset history must still match.
    bool operator==(const Contacts& other) const {
        return resets==other.resets && tick==other.tick && entries==other.entries;
    }
    void reset() {
        stream=next_world();
        entries.clear();
        tick=0;
        ++resets;
    }
    void add(Vec at,Surface surface,PersistentId soldierId=0,Vec incident={}) {
        entries.push_back({at,surface,soldierId,tick,incident});
    }
};
} // namespace top::range
