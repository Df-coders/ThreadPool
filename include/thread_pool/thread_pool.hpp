// ============================================================================
// threadpool: C++17 header-only thread pool built on standalone Asio.
//
//   namespace threadpool { class thread_pool; }
//
// Fixed-size pool of worker threads running one asio::io_context.
//
//   - submit(f, args...) -> std::future<R>   (exceptions land in the future)
//   - post(f, args...) fire-and-forget       (exceptions go to the error handler)
//   - Nested submission to the same pool is allowed (deadlock risk documented)
//   - Destructor drains pending tasks; stop() cancels pending submits
//   - Callables are invoked as rvalues: move-only / const / &&-qualified
//     operator() supported; a callable whose operator() only accepts lvalues
//     (& / const&) is a compile error
//
// MinGW note: define ASIO_DISABLE_SMALL_BLOCK_RECYCLING on MinGW g++
// (winpthreads) — asio's per-thread recycling allocator corrupts its cache under
// cross-thread post/run there (see .scratch/threadpool issue 02 / 08). The
// CMake `asio` INTERFACE target in this repo already carries that definition.
// ============================================================================
#pragma once

#include <asio.hpp>

#include <atomic>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace threadpool {

class thread_pool {
public:
    // Fixed-size pool; n == 0 is clamped to 1 (hardware_concurrency() can
    // report 0 when the platform can't probe it). Defaults to that value.
    explicit thread_pool(std::size_t n = std::thread::hardware_concurrency())
        : work_(asio::make_work_guard(io_)) {
        if (n == 0)
            n = 1;
        threads_.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            threads_.emplace_back([this] { io_.run(); });
    }

    // Drains pending tasks (they run to completion), then joins the workers.
    ~thread_pool() { shutdown(shutdown_kind::drain); }

    thread_pool(const thread_pool&) = delete;
    thread_pool& operator=(const thread_pool&) = delete;

    // Submit a task; returns std::future<R>. Exceptions thrown by the task are
    // stored in the future. Throws std::runtime_error if called after stop().
    //
    // The callable and args are captured by value (move-only supported) and the
    // callable is invoked as an rvalue via std::apply(std::move(f), ...).
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

        auto task = std::make_shared<std::packaged_task<R()>>(
            [f = std::forward<F>(f),
             args = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
                return std::apply(std::move(f), std::move(args));
            });
        std::future<R> fut = task->get_future();

        // If cancel_pending_ flips before this handler runs, it no-ops and the
        // packaged_task dies -> the future becomes broken_promise.
        enqueue([this, task] {
            if (cancel_pending_.load())
                return;
            (*task)();
        });
        return fut;
    }

    // Post a task fire-and-forget. Task exceptions are handed to the error
    // handler (set_error_handler); the default handler is std::terminate.
    // Throws std::runtime_error if called after stop().
    //
    // Unlike submit, queued posts are NOT cancelled by stop() — fire-and-forget
    // work that has already been accepted drains to completion. (Validated
    // prototype behavior; see .scratch/threadpool issue 02 / test strategy.)
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    void post(F&& f, Args&&... args) {
        auto bound = [this,
                      f = std::forward<F>(f),
                      args = std::make_tuple(std::forward<Args>(args)...)]() mutable {
            try {
                std::apply(std::move(f), std::move(args));
            } catch (...) {
                if (auto h = std::atomic_load(&error_handler_))
                    (*h)(std::current_exception());
                else
                    std::terminate();
            }
        };
        enqueue(std::move(bound));
    }

    // Cancel pending submits: futures that never started become broken_promise;
    // already-running tasks finish. Idempotent (safe to call after a prior
    // stop() or from the destructor). After stop(), submit/post throw.
    void stop() { shutdown(shutdown_kind::cancel); }

    // Set the handler invoked when a post()'d task throws; default is
    // std::terminate. Thread-safe: safe to call concurrently with tasks
    // running — a throwing task observes either the old or the new handler
    // (copy-on-write via atomic shared_ptr), never a torn state.
    void set_error_handler(std::function<void(std::exception_ptr)> h) {
        std::atomic_store(&error_handler_,
                          std::make_shared<const error_handler>(std::move(h)));
    }

private:
    enum class shutdown_kind { drain, cancel };

    // Enqueue a fully-bound handler. The accept/throw contract lives here in
    // one place: guards accepting_ under mtx_, then posts to the io_context.
    // Handler may be move-only (asio::post moves it into the queue).
    template <typename Handler>
    void enqueue(Handler&& handler) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!accepting_.load())
            throw std::runtime_error("thread_pool: submit/post on stopped pool");
        asio::post(io_, std::forward<Handler>(handler));
    }

    void shutdown(shutdown_kind kind) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            // Idempotent: stop() may already have shut down (destructor re-runs).
            if (!accepting_.exchange(false))
                return;
            cancel_pending_.store(kind == shutdown_kind::cancel);
        }
        work_.reset(); // allow run() to return once the queue drains
        for (auto& t : threads_)
            if (t.joinable())
                t.join();
    }

    using error_handler = std::function<void(std::exception_ptr)>;

    asio::io_context io_;
    asio::executor_work_guard<asio::io_context::executor_type> work_;
    std::vector<std::thread> threads_;
    std::atomic<bool> accepting_{true};
    std::atomic<bool> cancel_pending_{false};
    std::mutex mtx_; // serializes submit/post against shutdown
    std::shared_ptr<const error_handler> error_handler_;
};

} // namespace threadpool
