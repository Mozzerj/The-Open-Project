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
    std::vector<Row> rows_;
    std::unordered_map<Cell, std::size_t, Hash> heads_;
    std::vector<std::size_t> next_;

    std::int64_t cell(std::int64_t value) const {
        return value / width_ - (value % width_ < 0);
    }

public:
    explicit Spatial(const Entities<Point>& store, std::uint32_t width)
        : width_(width), rows_(store.rows().begin(), store.rows().end()) {
        if (!width)
            throw std::invalid_argument("zero cell width");
        heads_.reserve(rows_.size());
        next_.reserve(rows_.size());
        // One-based list links leave zero as the empty sentinel.
        for (const auto& row : rows_) {
            auto& head = heads_[{cell(row.value.x), cell(row.value.z)}];
            next_.push_back(head);
            head = next_.size();
        }
    }

    std::span<const Row> rows() const { return rows_; }

    // Replaces caller-owned output with point hits ordered by persistent ID.
    // Includes the origin entity if present. No result truncation.
    void query(Point origin, std::uint32_t radius, std::vector<std::size_t>& hits) const {
        hits.clear();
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
                    auto it = heads_.find({x, z});
                    if (it != heads_.end())
                        for (auto n = it->second; n; n = next_[n - 1])
                            check(n - 1);
                    if (z == top)
                        break;
                }
                if (x == right)
                    break;
            }
        }
        std::sort(hits.begin(), hits.end(), [&](auto a, auto b) {
            return rows_[a].id < rows_[b].id;
        });
    }
};
} // namespace top
