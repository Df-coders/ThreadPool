// ============================================================================
// PROTOTYPE — THROWAWAY, NOT THE REAL LIBRARY.
//
// Answers the question: "how should a thread pool be wired on top of
// asio::io_context + work_guard + N worker threads, with submit->future,
// post fire-and-forget, nested submission, drain-on-destruct and stop-cancel?"
//
// Rough on purpose: no full correctness, no polish, minimal error handling.
// Run (one command, from repo root):
//   g++ -std=c++17 -I third_party/asio-1.38.2 -DASIO_STANDALONE \
//       -D_WIN32_WINNT=0x0601 -DNOMINMAX -O1 prototype/thread_pool_proto.cpp \
//       -o /tmp/proto.exe -lws2_32 -lmswsock -pthread && /tmp/proto.exe
// ============================================================================
#include <asio.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace proto {

class thread_pool {
public:
    explicit thread_pool(std::size_t n = std::thread::hardware_concurrency())
        : work_(asio::make_work_guard(io_)) {
        if (n == 0)
            n = 1;
        threads_.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            threads_.emplace_back([this] { io_.run(); });
    }

    ~thread_pool() {
        shutdown(false); // destructor DRAINS: pending tasks run to completion
    }

    thread_pool(const thread_pool&) = delete;
    thread_pool& operator=(const thread_pool&) = delete;

    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

        // Pack the callable + args (move-only ok) into a move-only packaged_task.
        auto task = std::make_shared<std::packaged_task<R()>>(
            [f = std::forward<F>(f),
             args = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
                return std::apply(std::move(f), std::move(args));
            });
        std::future<R> fut = task->get_future();

        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (!accepting_.load())
                throw std::runtime_error("thread_pool: submit on stopped pool");
            // If cancel_pending_ flips before this runs, the wrapper no-ops and
            // the packaged_task dies -> future becomes broken_promise.
            asio::post(io_, [this, task] {
                if (cancel_pending_.load())
                    return; // never ran -> broken_promise
                (*task)();
            });
        }
        return fut;
    }

    template <typename F, typename... Args>
    void post(F&& f, Args&&... args) {
        auto bound = [this,
                      f = std::forward<F>(f),
                      args = std::make_tuple(std::forward<Args>(args)...)]() mutable {
            try {
                std::apply(std::move(f), std::move(args));
            } catch (...) {
                if (error_handler_)
                    error_handler_(std::current_exception());
                else
                    std::terminate();
            }
        };
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (!accepting_.load())
                throw std::runtime_error("thread_pool: post on stopped pool");
            asio::post(io_, std::move(bound));
        }
    }

    // Cancel pending tasks (their futures -> broken_promise); running ones finish.
    void stop() {
        shutdown(true);
    }

    void set_error_handler(std::function<void(std::exception_ptr)> h) {
        error_handler_ = std::move(h);
    }

private:
    void shutdown(bool cancel_pending) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            // Idempotent: stop() may already have shut down (destructor re-runs).
            if (!accepting_.exchange(false))
                return;
            cancel_pending_.store(cancel_pending);
        }
        work_.reset();               // allow run() to return once queue drains
        for (auto& t : threads_)
            if (t.joinable())
                t.join();
    }

    asio::io_context io_;
    asio::executor_work_guard<asio::io_context::executor_type> work_;
    std::vector<std::thread> threads_;
    std::atomic<bool> accepting_{true};
    std::atomic<bool> cancel_pending_{false};
    std::mutex mtx_; // serializes submit/post against shutdown
    std::function<void(std::exception_ptr)> error_handler_;
};

} // namespace proto

// ---------------------------------------------------------------------------
// Demo: push each wiring decision through a runnable case, print the outcome.
// ---------------------------------------------------------------------------
static int failures = 0;
#define CHECK(expr)                                                       \
    do {                                                                  \
        bool ok = (expr);                                                 \
        std::printf("  %-54s %s\n", #expr, ok ? "PASS" : "**FAIL**");     \
        if (!ok)                                                          \
            ++failures;                                                   \
    } while (0)

static int twice(int x) { return x * 2; }

int main() {
    using namespace proto;
    std::setvbuf(stdout, nullptr, _IONBF, 0); // line-buffer through pipes

    std::puts("[1] submit returns the value");
    {
        thread_pool pool(2);
        auto fut = pool.submit([] { return 21 * 2; });
        CHECK(fut.get() == 42);
    }

    std::puts("[2] submit: exception stored in future (not propagated at submit)");
    {
        thread_pool pool(2);
        auto fut = pool.submit([]() -> int { throw std::runtime_error("boom"); });
        bool threw_here = false;
        try {
            (void)fut.get();
        } catch (const std::runtime_error& e) {
            threw_here = (std::string(e.what()) == "boom");
        }
        CHECK(threw_here);
    }

    std::puts("[3] void return type");
    {
        thread_pool pool(2);
        std::atomic<int> ran{0};
        auto fut = pool.submit([&ran] { ran.fetch_add(1); });
        fut.get(); // void future
        CHECK(ran.load() == 1);
    }

    std::puts("[4] move-only callable + move-only argument");
    {
        thread_pool pool(2);
        auto fut = pool.submit(
            [](std::unique_ptr<int> p) { return *p * 10; },
            std::make_unique<int>(7));
        CHECK(fut.get() == 70);
    }

    std::puts("[5] argument perfect-forwarding (submit(f, a, b, c))");
    {
        thread_pool pool(2);
        auto fut = pool.submit([](int a, int b, int c) { return a + b + c; }, 1, 2, 3);
        CHECK(fut.get() == 6);
    }

    std::puts("[6] post fire-and-forget actually runs");
    {
        thread_pool pool(2);
        std::atomic<int> ran{0};
        pool.post([&ran] { ran.fetch_add(1); });
        pool.post([&ran] { ran.fetch_add(1); });
        pool.post([&ran] { ran.fetch_add(1); });
        pool.stop(); // wait for drain via stop (no pending cancel flag)
        CHECK(ran.load() == 3);
    }

    std::puts("[7] post: injected error handler receives the exception");
    {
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
    }

    std::puts("[8] nested submission: a task submits more tasks to the same pool");
    {
        thread_pool pool(4);
        std::atomic<int> sum{0};
        // One outer task fans out two inner tasks and waits on them (safe:
        // pool has 4 threads, outer task occupies one).
        auto fut = pool.submit([&] {
            auto a = pool.submit([&sum] { sum.fetch_add(1); return 1; });
            auto b = pool.submit([&sum] { sum.fetch_add(1); return 2; });
            return a.get() + b.get();
        });
        CHECK(fut.get() == 3);
        CHECK(sum.load() == 2);
    }

    std::puts("[9] destructor drains: tasks run before scope exits");
    {
        std::atomic<int> ran{0};
        {
            thread_pool pool(2);
            for (int i = 0; i < 10; ++i)
                pool.submit([&ran] { ran.fetch_add(1); });
        } // destructor joins -> all 10 ran
        CHECK(ran.load() == 10);
    }

    std::puts("[10] stop() cancels pending: future -> broken_promise");
    {
        // Determinism: pool(1) — running task sleeps 120ms and occupies the only
        // thread; pending_a/b are therefore guaranteed still queued when stop()
        // flips the cancel flag (well before 120ms elapses). Wrappers that run
        // after the flip no-op -> future broken_promise.
        thread_pool pool(1);
        auto running = pool.submit([] {
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
            return 1;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(30)); // running definitely started
        auto pending_a = pool.submit([] { return 2; });
        auto pending_b = pool.submit([] { return 3; });
        pool.stop(); // flips flag while running is still sleeping -> pending cancelled

        CHECK(running.get() == 1); // "正在跑的跑完" — result still delivered
        bool broken_a = false, broken_b = false;
        try { (void)pending_a.get(); } catch (const std::future_error& e) {
            broken_a = (e.code() == std::make_error_code(std::future_errc::broken_promise));
        }
        try { (void)pending_b.get(); } catch (const std::future_error& e) {
            broken_b = (e.code() == std::make_error_code(std::future_errc::broken_promise));
        }
        CHECK(broken_a && broken_b);
    }

    std::puts("[11] submit after stop throws");
    {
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

    std::printf("\n== %s: %d failure(s) ==\n", failures == 0 ? "ALL PASS" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
