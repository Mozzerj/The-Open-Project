// actors.hpp and entities.cpp use this file to publish only dirty entity rows after a successful batch.
// It uses batch.hpp to partition bounded work across the host's worker pool.
#pragma once

#include "batch.hpp"
#include "entities.hpp"
#include <utility>

namespace top {
// Caller freezes structural changes for this call. Compute is read-only apart
// from its scratch item. Publish must not mutate the store or throw.
// An absent pool runs the same work on the owner thread.
template<class T, class Output, class Compute, class Publish>
Batch::Result publish_changes(Entities<T>& store, std::span<Output> scratch,
                              const Compute& compute, Publish publish, Batch* pool = nullptr) {
    using Row = typename Entities<T>::Row;
    static_assert(std::is_nothrow_invocable_v<Publish&, const Row&, const Output&>);
    const auto dirty = store.dirty();
    if (scratch.size() < dirty.size())
        return {false, 0, false};
    if (dirty.empty())
        return {true, 0, true};

    const auto rows = store.rows();
    const bool dense = rows.size() == dirty.size();
    auto row_at = [&](std::size_t i) -> const Row& {
        return dense ? rows[i] : *store.get(dirty[i]);
    };
    auto item = [&](std::size_t i) { return compute(row_at(i), scratch[i]); };
    Batch::Result result{true, 0, false};
    if (pool) {
        result = pool->run(dirty.size(), item);
    } else {
        try {
            while (result.completed < dirty.size() && item(result.completed))
                ++result.completed;
            result.success = result.completed == dirty.size();
        } catch (...) {
            return result;
        }
    }
    if (result.success) {
        for (std::size_t i = 0; i < dirty.size(); ++i)
            publish(row_at(i), std::as_const(scratch[i]));
        store.acknowledge();
    }
    return result;
}
} // namespace top
