// contacts.hpp and range_cues.hpp use this file to expose immutable impact events and track each consumer's progress.
// Surface labels from sight.hpp and persistent entity IDs identify what each impact struck.
#pragma once
#include "sight.hpp"
#include "air_state.hpp"
#include "impact_material.hpp"
#include "../entities.hpp"

namespace top::range {
// Positive host identifies a vehicle. A negative host stores -(object index+1).
struct ContactFace {
    Skin skin{};
    int host{},part{};
    Vec local{},axis{};
    bool operator==(const ContactFace&) const = default;
    void attach(int id,int slot,const infantry::Frame& f,Vec p,Vec n) {
        host=id; part=slot;
        auto project=[&](Vec v){return Vec{infantry::dot(v,f.x),infantry::dot(v,f.y),infantry::dot(v,f.z)};};
        local=project(p-f.o);
        axis=project(n);
    }
};
struct Impact {
    Vec point{};
    Surface surface{};
    PersistentId soldierId{};
    std::int64_t born{};
    Vec incident{}; // World velocity at contact, before presentation filtering.
    Vec normal{}; // Oriented towards the incoming side when a surface supplies it.
    ContactFace face{};
    bool operator==(const Impact&) const = default;
};

// Borrowed through one synchronous update. A reset or a different session
// starts a new stream even when the next impact count happens to match.
struct ContactView {
    std::span<const Impact> entries;
    std::int64_t tick{};
    std::uint64_t stream{};
    std::uint64_t first{};
    const AirState* air{};
    std::uint64_t endSequence() const { return first+entries.size(); }
};

class ContactReader {
    std::uint64_t stream{};
    std::uint64_t next{},lost{};
public:
    std::uint64_t missed() const {return lost;}
    bool changed(ContactView log) const { return stream!=log.stream; }
    std::span<const Impact> read(ContactView log) {
        if(changed(log)) {
            stream=log.stream;
            next=0;
        }
        if(next<log.first) { lost+=log.first-next; next=log.first; }
        auto result=log.entries.subspan(std::size_t(next-log.first));
        next=log.endSequence();
        return result;
    }
};
} // namespace top::range
