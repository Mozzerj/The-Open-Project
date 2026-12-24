// contacts.hpp and range_cues.hpp use this file to expose immutable impact events and track each consumer's progress.
// Surface labels from sight.hpp and persistent entity IDs identify what each impact struck.
#pragma once
#include "sight.hpp"
#include "../entities.hpp"

namespace top::range {
struct Impact {
    Vec point{};
    Surface surface{};
    PersistentId soldierId{};
    std::int64_t born{};
    Vec incident{}; // World velocity at contact, before presentation filtering.
    bool operator==(const Impact&) const = default;
};

// Borrowed through one synchronous update. A reset or a different session
// starts a new stream even when the next impact count happens to match.
struct ContactView {
    std::span<const Impact> entries;
    std::int64_t tick{};
    std::uint64_t stream{};
};

class ContactReader {
    std::uint64_t stream{};
    std::size_t next{};
public:
    bool changed(ContactView log) const { return stream!=log.stream; }
    std::span<const Impact> read(ContactView log) {
        if(changed(log)) {
            stream=log.stream;
            next=0;
        }
        auto result=log.entries.subspan(next);
        next=log.entries.size();
        return result;
    }
};
} // namespace top::range
