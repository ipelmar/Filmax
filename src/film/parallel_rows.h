#pragma once

#include <atomic>
#include <future>
#include <thread>
#include <vector>
#include <algorithm>

namespace film {

inline std::atomic_flag parallelPassInUse = ATOMIC_FLAG_INIT;

// Run disjoint ranges synchronously. Small passes stay serial, and only one
// concurrent host render may start extra workers at a time.
template <class Work>
void parallelRows(int rows, std::size_t pixels, const Work& work) {
    constexpr unsigned maxWorkers = 8;
    const auto workers = std::min({maxWorkers, std::thread::hardware_concurrency(),
                                   static_cast<unsigned>(rows)});
    if (pixels < 200000 || workers < 2 ||
        parallelPassInUse.test_and_set(std::memory_order_acquire)) {
        work(0, rows);
        return;
    }
    struct ReleasePass {
        ~ReleasePass() { parallelPassInUse.clear(std::memory_order_release); }
    } release;

    std::vector<std::future<void>> tasks;
    tasks.reserve(workers-1);
    unsigned index = 0;
    for (; index+1 < workers; ++index) {
        const int first = static_cast<int>(std::size_t(rows)*index/workers);
        const int last = static_cast<int>(std::size_t(rows)*(index+1)/workers);
        try {
            tasks.push_back(std::async(std::launch::async, [&work, first, last] { work(first, last); }));
        } catch (const std::system_error&) {
            // A saturated host may decline new threads. Finish the remaining rows here.
            break;
        }
    }
    work(static_cast<int>(std::size_t(rows)*index/workers), rows);
    for (auto& task : tasks) task.get();
}

}  // namespace film
