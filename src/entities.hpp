// changes.hpp and contact_view.hpp use this file to separate persistent entity IDs from reusable live slots.
// It uses dense arrays for iteration and generation counters for stale handles.
#pragma once

#include <atomic>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace top {
using PersistentId = std::uint64_t;
struct Handle {
    std::uint64_t world{};
    std::size_t slot{};
    std::uint64_t generation{};
    bool operator==(const Handle&) const = default;
};

inline std::uint64_t next_world() {
    static std::atomic<std::uint64_t> next{1};
    auto id = next.load();
    while (id && !next.compare_exchange_weak(id, id + 1)) {}
    if (!id)
        throw std::overflow_error("world identities exhausted");
    return id;
}

// Single writer. One packed component per live entity in this first store.
// Views expire on mutation. Workers may only read a frozen store.
template<class T>
class Entities {
    static_assert(std::is_trivially_copyable_v<T> && std::is_nothrow_copy_assignable_v<T>);
    static constexpr auto none = std::numeric_limits<std::size_t>::max();
    struct Slot {
        std::uint64_t generation = 1;
        std::size_t row = none;
        std::size_t dirty = none;
    };
public:
    struct Row {
        PersistentId id;
        Handle handle;
        T value;
    };

    explicit Entities(std::size_t capacity) : slots_(capacity) {
        rows_.reserve(capacity);
        dirty_.reserve(capacity);
        free_.reserve(capacity);
        ids_.reserve(capacity);
        while (capacity)
            free_.push_back(--capacity);
    }
    Entities(const Entities&) = delete;
    Entities& operator=(const Entities&) = delete;

    std::optional<Handle> create(PersistentId id, const T& value) {
        if (!id || free_.empty())
            return {};
        const auto index = free_.back();
        auto& slot = slots_[index];
        Handle handle{world_, index, slot.generation};
        if (!ids_.emplace(id, handle).second)
            return {};
        free_.pop_back();
        slot.row = rows_.size();
        rows_.push_back({id, handle, value});
        mark(handle);
        return handle;
    }

    std::optional<Handle> resolve(PersistentId id) const {
        auto it = ids_.find(id);
        if (it == ids_.end())
            return {};
        return it->second;
    }

    const Row* get(Handle h) const {
        if (h.world != world_ || h.slot >= slots_.size())
            return nullptr;
        const auto& slot = slots_[h.slot];
        return slot.row != none && h.generation == slot.generation
            ? &rows_[slot.row] : nullptr;
    }

    bool set(Handle h, const T& value) {
        if (!get(h))
            return false;
        rows_[slots_[h.slot].row].value = value;
        mark(h);
        return true;
    }

    bool erase(Handle h) {
        const auto* row = get(h);
        if (!row)
            return false;
        ids_.erase(row->id);
        auto& slot = slots_[h.slot];
        if (slot.dirty != none) {
            dirty_[slot.dirty] = dirty_.back();
            slots_[dirty_.back().slot].dirty = slot.dirty;
            dirty_.pop_back();
            slot.dirty = none;
        }
        rows_[slot.row] = rows_.back();
        slots_[rows_.back().handle.slot].row = slot.row;
        rows_.pop_back();
        slot.row = none;
        if (++slot.generation != 0)
            free_.push_back(h.slot); // retire on wrap
        return true;
    }

    std::span<const Row> rows() const { return rows_; }
    std::span<const Handle> dirty() const { return dirty_; }

    // Acknowledge only after consuming the entire frozen batch.
    void acknowledge() {
        for (auto h : dirty_)
            slots_[h.slot].dirty = none;
        dirty_.clear();
    }

private:
    void mark(Handle h) {
        auto& index = slots_[h.slot].dirty;
        if (index == none) {
            index = dirty_.size();
            dirty_.push_back(h);
        }
    }

    const std::uint64_t world_ = next_world();
    std::vector<Slot> slots_;
    std::vector<Row> rows_;
    std::vector<std::size_t> free_;
    std::vector<Handle> dirty_;
    std::unordered_map<PersistentId, Handle> ids_;
};
} // namespace top
