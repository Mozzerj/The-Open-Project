// changes.hpp and soil_view.hpp use this file to partition bounded work across the host's worker pool.
// It uses standard threads and condition variables to join each batch.
#pragma once
#include "engine/core/worker_budget.hpp"

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace top {
// One synchronous batch at a time. A returned success is a publication barrier.
// Callbacks must be thread-safe and write only to their own scratch output.
class Batch {
    WorkerBudget budget_;
public:
    struct Result {
        bool accepted;
        std::size_t completed;
        bool success;
    };
    std::size_t capacity() const { return capacity_; }
    Batch(std::size_t workers, std::size_t capacity) : budget_(workers),capacity_(capacity) {
        if (!workers || !capacity)
            throw std::invalid_argument("positive workers and capacity required");
        workers=budget_.count();
        threads_.reserve(workers);
        try {
            for (std::size_t i = 0; i < workers; ++i)
                threads_.emplace_back([this] { work(); });
        } catch (...) {
            shutdown();
            throw;
        }
    }
    ~Batch() { shutdown(); }

    Result run(std::size_t count, std::function<bool(std::size_t)> task) {
        std::unique_lock lock(mutex_);
        if (busy_ || count > capacity_ || !task)
            return {false, 0, false};
        if (!count)
            return {true, 0, true};
        busy_ = true;
        if(threads_.empty()) {
            lock.unlock();
            std::size_t completed=0;
            try {while(completed<count && task(completed)) ++completed;}
            catch(...) {} // Same rejection and scratch semantics as a worker failure.
            lock.lock();
            busy_=false;
            return {true,completed,completed==count};
        }
        task_ = std::move(task);
        next_ = completed_ = 0;
        count_ = count;
        cancelled_ = false;
        ready_.notify_all();
        done_.wait(lock, [&] { return next_ == count_ && active_ == 0; });
        task = std::move(task_);
        busy_ = false;
        return {true, completed_, !cancelled_ && completed_ == count_};
    }

private:
    void shutdown() {
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        ready_.notify_all();
        for (auto& thread : threads_)
            thread.join();
    }

    void work() {
        std::unique_lock lock(mutex_);
        for (;;) {
            ready_.wait(lock, [&] { return stopping_ || next_ < count_; });
            if (stopping_)
                return;
            const auto first = next_;
            next_ += std::min<std::size_t>(32, count_ - next_);
            const auto end = next_;
            ++active_;
            lock.unlock();
            auto i = first;
            try {
                while (i < end && task_(i))
                    ++i;
            } catch (...) {
                // Treat a throwing item like a rejected item. Join all claimed work.
            }
            lock.lock();
            completed_ += i - first;
            if (i != end) {
                cancelled_ = true;
                next_ = count_;
            }
            --active_;
            if (next_ == count_ && !active_)
                done_.notify_one();
        }
    }

    const std::size_t capacity_;
    std::mutex mutex_;
    std::condition_variable ready_, done_;
    std::vector<std::thread> threads_;
    std::function<bool(std::size_t)> task_;
    std::size_t next_{}, count_{}, active_{}, completed_{};
    bool stopping_{}, busy_{}, cancelled_{};
};
} // namespace top
