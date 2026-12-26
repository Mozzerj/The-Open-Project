// CPU batches and terrain queues share this process-wide worker allowance.
// Reserve on pool construction, release only after joins. Saturated pools run inline.
#pragma once
#include <algorithm>
#include <atomic>
#include <thread>

namespace top {
class WorkerBudget {
    static inline std::atomic_size_t available{std::max(3u,std::thread::hardware_concurrency())-1u};
    std::size_t held{};
public:
    explicit WorkerBudget(std::size_t requested) {
        auto n=available.load(std::memory_order_relaxed);
        do { held=std::min(n,requested); }
        while(!available.compare_exchange_weak(n,n-held,std::memory_order_relaxed));
    }
    WorkerBudget(const WorkerBudget&)=delete;
    WorkerBudget& operator=(const WorkerBudget&)=delete;
    ~WorkerBudget(){available.fetch_add(held,std::memory_order_relaxed);}
    std::size_t count() const {return held;}
};
}
