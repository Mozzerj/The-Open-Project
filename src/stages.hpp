// movement.cpp and spatial.cpp use this file to run ordered batches with explicit completion barriers.
// It uses batch.hpp to partition bounded work across the host's worker pool.
#pragma once

#include "batch.hpp"
#include <span>

namespace top {
// Synchronous barriers. The owner publishes scratch only after all stages pass.
struct Stage {
    std::size_t count;
    std::function<bool(std::size_t)> item;
};
struct Progress {
    std::size_t finished_stages{};
    Batch::Result last{true, 0, true};
};

inline Progress run_stages(std::span<const Stage> stages, Batch* pool = nullptr) {
    Progress progress;
    for (const auto& stage : stages) {
        auto& result = progress.last;
        if (pool) {
            result = pool->run(stage.count, stage.item);
        } else {
            if (!stage.item)
                return {progress.finished_stages, {false, 0, false}};
            result = {true, 0, false};
            try {
                while (result.completed < stage.count && stage.item(result.completed))
                    ++result.completed;
                result.success = result.completed == stage.count;
            } catch (...) {
                return progress;
            }
        }
        if (!result.success)
            break;
        ++progress.finished_stages;
    }
    return progress;
}
} // namespace top
