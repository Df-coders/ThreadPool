// Consumer example for thread_pool. Build + run:
//   cmake -S . -B build && cmake --build build && ./build/examples/thread_pool_example.exe
#include <thread_pool/thread_pool.hpp>

#include <atomic>
#include <cstdio>
#include <exception>
#include <future>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>
#include <vector>

using threadpool::thread_pool;

int main() {
    // --- Fixed-size pool: 4 worker threads (default is hardware_concurrency) ---
    thread_pool pool(4);

    // --- submit: get a result back via std::future ---
    auto fut = pool.submit([] { return 21 * 2; });
    std::printf("submit result : 21 * 2 = %d\n", fut.get());

    // --- submit: exceptions are stored in the future, not thrown at submit ---
    auto bad = pool.submit([]() -> int { throw std::runtime_error("boom"); });
    try {
        (void)bad.get();
    } catch (const std::runtime_error& e) {
        std::printf("submit exception: caught \"%s\" from future.get()\n", e.what());
    }

    // --- post: fire-and-forget; stop() drains accepted posts to completion ---
    std::atomic<int> posts_ran{0};
    for (int i = 0; i < 10; ++i)
        pool.post([&posts_ran] { posts_ran.fetch_add(1); });
    pool.stop(); // stops accepting new work, drains the 10 queued posts
    std::printf("post          : %d/10 fire-and-forget tasks ran (drained by stop)\n",
                posts_ran.load());

    // --- post: route task exceptions to an injected error handler ---
    {
        thread_pool p(2);
        p.set_error_handler([](std::exception_ptr ep) {
            try {
                std::rethrow_exception(ep);
            } catch (const std::runtime_error& e) {
                std::printf("post error    : handler saw \"%s\"\n", e.what());
            }
        });
        p.post([] { throw std::runtime_error("post-boom"); });
        p.stop();
    }

    // --- multi-task concurrency: 8 tasks spread across the 4 workers ---
    thread_pool pool2(4);
    std::mutex ids_mtx;
    std::set<std::thread::id> worker_ids;
    std::vector<std::future<void>> tasks;
    for (int i = 0; i < 8; ++i) {
        tasks.push_back(pool2.submit([&] {
            std::lock_guard<std::mutex> lk(ids_mtx);
            worker_ids.insert(std::this_thread::get_id());
        }));
    }
    for (auto& f : tasks)
        f.get();
    std::printf("concurrency   : %zu distinct worker threads ran %zu tasks\n",
                worker_ids.size(), tasks.size());

    // --- destructor drains: pending tasks run before the pool is destroyed ---
    std::atomic<int> drained{0};
    {
        thread_pool p(2);
        for (int i = 0; i < 5; ++i)
            p.submit([&drained] { drained.fetch_add(1); });
    } // destructor joins workers; all 5 tasks have run
    std::printf("destructor    : %d/5 submitted tasks ran before pool destroyed\n", drained.load());

    return 0;
}
