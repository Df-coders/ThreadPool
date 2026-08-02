// Unit tests 1-5 (per .scratch/threadpool issue 04): submit contract.
#include <doctest/doctest.h>
#include <thread_pool/thread_pool.hpp>

#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>

using threadpool::thread_pool;

TEST_CASE("submit returns the value") {
    thread_pool pool(2);
    auto fut = pool.submit([] { return 21 * 2; });
    CHECK(fut.get() == 42);
}

TEST_CASE("submit stores exceptions in the future") {
    thread_pool pool(2);
    auto fut = pool.submit([]() -> int { throw std::runtime_error("boom"); });
    bool caught = false;
    try {
        (void)fut.get();
    } catch (const std::runtime_error& e) {
        caught = (std::string(e.what()) == "boom");
    }
    CHECK(caught);
}

TEST_CASE("submit supports void return type") {
    thread_pool pool(2);
    std::atomic<int> ran{0};
    auto fut = pool.submit([&ran] { ran.fetch_add(1); });
    fut.get();
    CHECK(ran.load() == 1);
}

TEST_CASE("submit supports move-only callable and arguments") {
    thread_pool pool(2);
    auto fut = pool.submit(
        [](std::unique_ptr<int> p) { return *p * 10; },
        std::make_unique<int>(7));
    CHECK(fut.get() == 70);
}

TEST_CASE("submit supports a move-only callable") {
    thread_pool pool(2);
    // The callable itself is move-only: a lambda move-capturing a unique_ptr.
    auto mover = [p = std::make_unique<int>(7)]() { return *p * 10; };
    auto fut = pool.submit(std::move(mover));
    CHECK(fut.get() == 70);
}

TEST_CASE("submit forwards arguments") {
    thread_pool pool(2);
    auto fut = pool.submit([](int a, int b, int c) { return a + b + c; }, 1, 2, 3);
    CHECK(fut.get() == 6);
}
