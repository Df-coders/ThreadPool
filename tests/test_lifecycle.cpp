// Lifecycle tests 11-13 (per .scratch/threadpool issue 04): drain / cancel / stopped.
#include <doctest/doctest.h>
#include <thread_pool/thread_pool.hpp>

#include <atomic>
#include <chrono>
#include <future>
#include <stdexcept>
#include <thread>

using threadpool::thread_pool;

TEST_CASE("destructor drains submitted tasks") {
    constexpr int TASKS = 10;
    std::atomic<int> ran{0};
    {
        thread_pool pool(2);
        for (int i = 0; i < TASKS; ++i)
            pool.submit([&ran] { ran.fetch_add(1); });
    } // destructor joins -> all 10 ran
    CHECK(ran.load() == TASKS);
}

TEST_CASE("stop cancels pending futures and lets running tasks finish") {
    // Determinism: pool(1) — the running task sleeps 120ms and occupies the only
    // thread, so pending_a/b are guaranteed still queued when stop() flips the
    // cancel flag (well before 120ms elapses).
    thread_pool pool(1);
    auto running = pool.submit([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        return 1;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(30)); // running definitely started
    auto pending_a = pool.submit([] { return 2; });
    auto pending_b = pool.submit([] { return 3; });
    pool.stop();

    CHECK(running.get() == 1); // "正在跑的跑完" — result still delivered
    bool broken_a = false, broken_b = false;
    try {
        (void)pending_a.get();
    } catch (const std::future_error& e) {
        broken_a = (e.code() == std::make_error_code(std::future_errc::broken_promise));
    }
    try {
        (void)pending_b.get();
    } catch (const std::future_error& e) {
        broken_b = (e.code() == std::make_error_code(std::future_errc::broken_promise));
    }
    CHECK(broken_a);
    CHECK(broken_b);
}

TEST_CASE("submit after stop throws") {
    thread_pool pool(2);
    pool.stop();
    bool threw = false;
    try {
        (void)pool.submit([] { return 1; });
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}
