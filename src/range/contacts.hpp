#pragma once
#include "sight.hpp"
#include "../entities.hpp"

namespace top::range {
struct Impact {
    Vec point{};
    Surface surface{};
    PersistentId soldierId{};
    std::int64_t born{};
    bool operator==(const Impact&) const = default;
};

// Diagnostic history for the current run. An event key is (epoch, row).
// Simulation owns the history. Presentation consumers retain only their cursor.
struct Contacts {
    std::vector<Impact> entries;
    std::int64_t tick{};
    std::uint64_t epoch{};
    bool operator==(const Contacts&) const = default;
    void reset() {
        entries.clear();
        tick=0;
        ++epoch;
    }
    void add(Vec at,Surface surface,PersistentId soldierId=0) {
        entries.push_back({at,surface,soldierId,tick});
    }
};

// Bind one reader to one session and advance it only on committed views.
class ContactReader {
    std::uint64_t epoch{};
    std::size_t next{};
public:
    bool changed(const Contacts& log) const { return epoch!=log.epoch; }
    // The returned read view expires on the next simulation mutation.
    std::span<const Impact> read(const Contacts& log) {
        if(changed(log)) {
            epoch=log.epoch;
            next=0;
        }
        auto result=std::span<const Impact>(log.entries).subspan(next);
        next=log.entries.size();
        return result;
    }
};
} // namespace top::range
