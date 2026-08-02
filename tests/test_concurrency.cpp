// Concurrency tests 8-10 (per .scratch/threadpool issue 04).
#include <doctest/doctest.h>
#include <thread_pool/thread_pool.hpp>

#include <async_utils.hpp>

#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include <vector>

using threadpool::thread_pool;

TEST_CASE("concurrent submit/post from multiple threads is thread-safe") {
    constexpr int PRODUCERS = 8;
    constexpr int PER_PRODUCER = 50;
    thread_pool pool(4);
    std::atomic<int> sum{0};
    std::atomic<int> posts{0};

    std::vector<std::thread> producers;
    producers.reserve(PRODUCERS);
    for (int p = 0; p < PRODUCERS; ++p) {
        producers.emplace_back([&pool, &sum, &posts] {
            for (int i = 0; i < PER_PRODUCER; ++i) {
                auto fut = pool.submit([&sum, i] { sum.fetch_add(1); return i; });
                (void)fut.get(); // must not throw
                pool.post([&posts] { posts.fetch_add(1); });
            }
        });
    }
    for (auto& t : producers)
        t.join();

    pool.stop();
    CHECK(sum.load() == PRODUCERS * PER_PRODUCER);
    CHECK(posts.load() == PRODUCERS * PER_PRODUCER);
}

TEST_CASE("nested submission without blocking wait") {
    constexpr int INNER = 20;
    thread_pool pool(2);
    std::atomic<int> ran{0};
    // Outer task fans out inner posts fire-and-forget and returns immediately —
    // never blocks a worker on a future that might not be scheduled (deadlock-avoiding).
    auto fut = pool.submit([&] {
        for (int i = 0; i < INNER; ++i)
            pool.post([&ran] { ran.fetch_add(1); });
        return 7;
    });
    CHECK(fut.get() == 7);
    // Poll for the inner posts instead of relying on stop()-drain ordering;
    // exercises the tp_test::wait_until helper (async_utils.hpp).
    CHECK(tp_test::wait_until([&] { return ran.load() == INNER; },
                              std::chrono::seconds(2)));
    pool.stop();
    CHECK(ran.load() == INNER);
}

TEST_CASE("parallel execution is faster than serial") {
    constexpr int TASKS = 8;
    const auto work = [] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); };

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < TASKS; ++i)
        work();
    auto serial = std::chrono::steady_clock::now() - t0;

    thread_pool pool(4);
    auto t1 = std::chrono::steady_clock::now();
    std::vector<std::future<void>> futs;
    futs.reserve(TASKS);
    for (int i = 0; i < TASKS; ++i)
        futs.push_back(pool.submit(work));
    for (auto& f : futs)
        f.get();
    auto parallel = std::chrono::steady_clock::now() - t1;

    MESSAGE("serial=", std::chrono::duration_cast<std::chrono::milliseconds>(serial).count(),
            "ms  parallel=", std::chrono::duration_cast<std::chrono::milliseconds>(parallel).count(), "ms");
    // 8x50ms serial (~400ms) vs 4 workers (~100ms + overhead): a 2x+ margin.
    CHECK(parallel < serial);
}
