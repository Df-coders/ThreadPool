// Consumer example for thread_pool. Build + run:
//   cmake -S . -B build && cmake --build build && ./build/examples/thread_pool_example.exe
#include <thread_pool/thread_pool.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <future>
#include <stdexcept>
#include <string>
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

    // --- multi-task concurrency: wall-clock speedup over serial ---
    constexpr int TASKS = 8;
    const auto work = [] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); };

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < TASKS; ++i)
        work();
    auto serial = std::chrono::steady_clock::now() - t0;

    thread_pool pool2(4);
    auto t1 = std::chrono::steady_clock::now();
    std::vector<std::future<void>> futs;
    for (int i = 0; i < TASKS; ++i)
        futs.push_back(pool2.submit(work));
    for (auto& f : futs)
        f.get();
    auto parallel = std::chrono::steady_clock::now() - t1;

    std::printf("concurrency   : %d x 50ms  serial=%lldms  pool=%lldms\n",
                TASKS,
                static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(serial).count()),
                static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(parallel).count()));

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
