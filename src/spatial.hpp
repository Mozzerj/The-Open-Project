// movement.cpp and spatial.cpp use this file to query an immutable spatial snapshot by entity.
// It uses entities.hpp to separate persistent entity IDs from reusable live slots.
#pragma once

#include "entities.hpp"
#include <algorithm>
#include <bit>
#include <functional>

namespace top {
// Integer units are supplied by the caller. Y is the vertical axis.
struct Point {
    std::int64_t x, y, z;
    bool operator==(const Point&) const = default;
};

inline bool within(Point a, Point b, std::uint32_t radius) {
    // The unsigned difference is exact even across the signed coordinate limits.
    std::uint64_t remaining = std::uint64_t{radius} * radius;
    auto accept = [&](std::int64_t u, std::int64_t v) {
        auto d = static_cast<std::uint64_t>(std::max(u, v)) -
                 static_cast<std::uint64_t>(std::min(u, v));
        if (d > radius || d * d > remaining)
            return false;
        remaining -= d * d;
        return true;
    };
    return accept(a.x, b.x) && accept(a.z, b.z) && accept(a.y, b.y);
}

// Independent, read-only snapshot. Entry indices are valid only for this snapshot.
class Spatial {
    struct Cell {
        std::int64_t x, z;
        bool operator==(const Cell&) const = default;
    };
    struct Hash {
        std::size_t operator()(Cell c) const noexcept {
            auto x = static_cast<std::uint64_t>(c.x) * 0x9e3779b97f4a7c15ULL;
            auto z = static_cast<std::uint64_t>(c.z) * 0xbf58476d1ce4e5b9ULL;
            return static_cast<std::size_t>(x ^ std::rotl(z, 29));
        }
    };
    using Row = Entities<Point>::Row;
    std::int64_t width_;
    std::size_t reuse_limit_;
    std::vector<Row> rows_;
    struct Bucket {
        std::size_t head{}, count{}, ordered{};
    };
    struct Ordered {
        Point low, high;
        std::vector<std::size_t> indices;

        bool covered(Point centre, std::uint32_t radius) const {
            // The most distant corner combines the farther endpoint on each axis.
            auto farthest = [](std::int64_t a, std::int64_t b, std::int64_t c) {
                if (c <= a) return b;
                if (c >= b) return a;
                return static_cast<std::uint64_t>(c) - static_cast<std::uint64_t>(a) >
                       static_cast<std::uint64_t>(b) - static_cast<std::uint64_t>(c) ? a : b;
            };
            return within({farthest(low.x, high.x, centre.x), farthest(low.y, high.y, centre.y),
                           farthest(low.z, high.z, centre.z)}, centre, radius);
        }
    };
    std::unordered_map<Cell, Bucket, Hash> buckets_;
    std::vector<Ordered> ordered_;
    std::vector<std::size_t> next_;

    std::int64_t cell(std::int64_t value) const {
        return value / width_ - (value % width_ < 0);
    }

public:
    explicit Spatial(const Entities<Point>& store, std::uint32_t width)
        : width_(width), rows_(store.rows().begin(), store.rows().end()) {
        if (!width)
            throw std::invalid_argument("zero cell width");
        // One reusable list per snapshot row. Limit the small-buffer exemption
        // to a 2 MiB working set, keeping the original 64-entry floor.
        constexpr std::size_t entries = (2 * 1024 * 1024) / sizeof(std::size_t);
        reuse_limit_ = std::clamp<std::size_t>(
            entries / std::max<std::size_t>(1, rows_.size()), 64, 256);
        buckets_.reserve(rows_.size());
        next_.reserve(rows_.size());
        // One-based list links leave zero as the empty sentinel.
        for (const auto& row : rows_) {
            auto& bucket = buckets_[{cell(row.value.x), cell(row.value.z)}];
            next_.push_back(bucket.head);
            bucket.head = next_.size();
            ++bucket.count;
        }
        // Avoid allocating a separate ordered list for small cells.
        constexpr std::size_t dense_threshold = 64;
        for (auto& entry : buckets_) {
            auto& bucket = entry.second;
            if (bucket.count < dense_threshold)
                continue;
            auto point = rows_[bucket.head - 1].value;
            auto& block = ordered_.emplace_back(Ordered{point, point, {}});
            bucket.ordered = ordered_.size();
            block.indices.reserve(bucket.count);
            for (auto n = bucket.head; n; n = next_[n - 1]) {
                auto p = rows_[n - 1].value;
                block.low = {std::min(block.low.x, p.x), std::min(block.low.y, p.y),
                             std::min(block.low.z, p.z)};
                block.high = {std::max(block.high.x, p.x), std::max(block.high.y, p.y),
                              std::max(block.high.z, p.z)};
                block.indices.push_back(n - 1);
            }
            std::sort(block.indices.begin(), block.indices.end(), [&](auto a, auto b) {
                return rows_[a].id < rows_[b].id;
            });
        }
    }

    std::span<const Row> rows() const { return rows_; }

    // Replaces caller-owned output with point hits ordered by persistent ID.
    // Includes the origin entity if present. No result truncation.
    template<class Allocator>
    void query(Point origin, std::uint32_t radius, std::vector<std::size_t, Allocator>& hits) const {
        hits.clear();
        const Ordered* covered = nullptr;
        auto check = [&](std::size_t i) {
            if (within(rows_[i].value, origin, radius))
                hits.push_back(i);
        };
        constexpr auto low = std::numeric_limits<std::int64_t>::min();
        constexpr auto high = std::numeric_limits<std::int64_t>::max();
        auto lower = [&](std::int64_t c) { return cell(std::max(low + radius, c) - radius); };
        auto upper = [&](std::int64_t c) { return cell(std::min(high - radius, c) + radius); };
        const auto left = lower(origin.x), right = upper(origin.x);
        const auto bottom = lower(origin.z), top = upper(origin.z);
        // Range spans are bounded by twice the 32-bit radius. Divide to avoid
        // multiplying two potentially large spans or walking empty space.
        if (static_cast<std::uint64_t>(right - left + 1) >
            rows_.size() / static_cast<std::uint64_t>(top - bottom + 1)) {
            for (std::size_t i = 0; i < rows_.size(); ++i)
                check(i);
        } else {
            for (auto x = left;; ++x) {
                for (auto z = bottom;; ++z) {
                    auto it = buckets_.find({x, z});
                    if (it != buckets_.end()) {
                        const auto& bucket = it->second;
                        if (!covered && bucket.ordered &&
                            ordered_[bucket.ordered - 1].covered(origin, radius)) {
                            covered = &ordered_[bucket.ordered - 1];
                        } else {
                            for (auto n = bucket.head; n; n = next_[n - 1])
                                check(n - 1);
                        }
                    }
                    if (z == top)
                        break;
                }
                if (x == right)
                    break;
            }
        }
        auto by_id = [&](auto a, auto b) { return rows_[a].id < rows_[b].id; };
        std::sort(hits.begin(), hits.end(), by_id);
        if (covered)
            merge(hits, covered->indices);
        // Release exceptional crowd-sized buffers once their live range collapses.
        // Leave ordinary small fluctuations alone to avoid repeated reallocations.
        const bool collapse = hits.size() < hits.capacity() / 16;
        if (hits.capacity() > 64 && hits.size() < hits.capacity() / 4 &&
            (hits.capacity() > reuse_limit_ || collapse))
            std::vector<std::size_t, Allocator>(hits, hits.get_allocator()).swap(hits);
    }

private:
    template<class Allocator>
    void merge(std::vector<std::size_t, Allocator>& hits, const std::vector<std::size_t>& block) const {
        // Merge backwards so unread hits survive and no temporary list is needed.
        auto by_id = [&](auto a, auto b) { return rows_[a].id < rows_[b].id; };
        auto i = hits.size(), j = block.size();
        hits.resize(i + j);
        while (j) {
            auto out = i + j - 1;
            if (i && by_id(block[j - 1], hits[i - 1]))
                hits[out] = hits[--i];
            else
                hits[out] = block[--j];
        }
    }
};
} // namespace top
