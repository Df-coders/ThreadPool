// Unit tests 6-7 (per .scratch/threadpool issue 04): post contract.
#include <doctest/doctest.h>
#include <thread_pool/thread_pool.hpp>

#include <atomic>
#include <exception>
#include <stdexcept>
#include <string>

using threadpool::thread_pool;

TEST_CASE("post executes fire-and-forget") {
    thread_pool pool(2);
    std::atomic<int> ran{0};
    pool.post([&ran] { ran.fetch_add(1); });
    pool.post([&ran] { ran.fetch_add(1); });
    pool.post([&ran] { ran.fetch_add(1); });
    pool.stop(); // drains: accepted posts run to completion (issue 05 semantics)
    CHECK(ran.load() == 3);
}

TEST_CASE("post routes task exceptions to the injected error handler") {
    thread_pool pool(2);
    std::atomic<bool> caught{false};
    pool.set_error_handler([&caught](std::exception_ptr ep) {
        try {
            std::rethrow_exception(ep);
        } catch (const std::runtime_error& e) {
            caught = (std::string(e.what()) == "post-boom");
        }
    });
    pool.post([] { throw std::runtime_error("post-boom"); });
    pool.stop();
    CHECK(caught.load());
    // Default handler (std::terminate) is deliberately not tested.
}
