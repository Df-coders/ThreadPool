// ============================================================================
// threadpool: C++17 header-only thread pool built on the standard library.
//
//   namespace threadpool { class thread_pool; }
//
// Fixed-size pool of worker threads around a mutex+condvar task queue.
//
//   - submit(f, args...) -> std::future<R>   (exceptions land in the future)
//   - post(f, args...) fire-and-forget       (exceptions go to the error handler)
//   - Nested submission to the same pool is allowed (deadlock risk documented)
//   - Destructor drains pending tasks; stop() cancels pending submits
//   - Callables are invoked as rvalues: move-only / const / &&-qualified
//     operator() supported; a callable whose operator() only accepts lvalues
//     (& / const&) is a compile error
//
// Zero third-party dependencies — only the C++17 standard library. The previous
// standalone-Asio backend was replaced per docs/adr/0001-pure-std-threadpool-backend.md.
// ============================================================================
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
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
    explicit thread_pool(std::size_t n = std::thread::hardware_concurrency()) {
        if (n == 0)
            n = 1;
        threads_.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            threads_.emplace_back([this] { worker_loop(); });
    }

    // Drains pending tasks (they run to completion), then joins the workers.
    ~thread_pool() { shutdown(/*cancel=*/false); }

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

        // packaged_task owns the (move-only) callable and wires the future:
        // invoking it runs the task, and any exception is stored in the shared
        // state the returned future reads.
        auto pt = std::make_shared<std::packaged_task<R()>>(
            [f = std::forward<F>(f),
             args = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
                return std::apply(std::move(f), std::move(args));
            });
        std::future<R> fut = pt->get_future();

        enqueue(std::make_unique<submit_task<R>>(std::move(pt)));
        return fut;
    }

    // Post a task fire-and-forget. Task exceptions are handed to the error
    // handler (set_error_handler); the default handler is std::terminate.
    // Throws std::runtime_error if called after stop().
    //
    // Unlike submit, queued posts are NOT cancelled by stop() — fire-and-forget
    // work that has already been accepted drains to completion.
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    void post(F&& f, Args&&... args) {
        // Bind the callable + args by value (move-only supported); the user
        // callable is invoked as an rvalue via std::apply(std::move(f), ...).
        auto bound = [f = std::forward<F>(f),
                      args = std::make_tuple(std::forward<Args>(args)...)]() mutable {
            std::apply(std::move(f), std::move(args));
        };
        enqueue(std::make_unique<post_task<decltype(bound)>>(this, std::move(bound)));
    }

    // Cancel pending submits: futures that never started become broken_promise;
    // already-running tasks finish. Idempotent (safe to call after a prior
    // stop() or from the destructor). After stop(), submit/post throw.
    void stop() { shutdown(/*cancel=*/true); }

    // Set the handler invoked when a post()'d task throws; default is
    // std::terminate. Thread-safe: safe to call concurrently with tasks
    // running — a throwing task observes either the old or the new handler
    // (copy-on-write via atomic shared_ptr), never a torn state.
    void set_error_handler(std::function<void(std::exception_ptr)> h) {
        std::atomic_store(&error_handler_,
                          std::make_shared<const error_handler>(std::move(h)));
    }

private:
    using error_handler = std::function<void(std::exception_ptr)>;

    // --- task types ------------------------------------------------------
    // Type-erased, move-only task. The queue owns exactly one of these at a
    // time (unique_ptr); a worker moves it out and runs it outside the lock.
    // `cancellable` distinguishes submit (purged on stop) from post (drained).
    struct task {
        explicit task(bool canc) : cancellable(canc) {}
        bool cancellable;
        virtual ~task() = default;
        virtual void run() = 0;
    };

    // Submit task: holds the packaged_task that wires the future. Destroying
    // it without invoking breaks the promise (future -> broken_promise).
    template <typename R>
    struct submit_task : task {
        explicit submit_task(std::shared_ptr<std::packaged_task<R()>> pt)
            : task{/*cancellable=*/true}, pt_(std::move(pt)) {}
        void run() override { (*pt_)(); }  // packaged_task swallows exceptions
        std::shared_ptr<std::packaged_task<R()>> pt_;
    };

    // Post task: holds the bound callable by value (move-only OK) plus the
    // owning pool, whose current error handler is read at run time.
    template <typename F>
    struct post_task : task {
        post_task(thread_pool* owner, F&& f)
            : task{/*cancellable=*/false}, owner_(owner), f_(std::forward<F>(f)) {}
        void run() override {
            try {
                f_();
            } catch (...) {
                auto h = owner_->current_error_handler();
                if (h)
                    (*h)(std::current_exception());
                else
                    std::terminate();
            }
        }
        thread_pool* owner_;
        F f_;
    };

    // --- core ------------------------------------------------------------
    // Worker loop: wait for a task or shutdown; exit only when stopping AND
    // the queue is empty (so destructor drain and stop-drain both complete).
    void worker_loop() {
        for (;;) {
            std::unique_ptr<task> t;
            {
                std::unique_lock<std::mutex> lk(mtx_);
                cv_.wait(lk, [&] { return stopping_ || !queue_.empty(); });
                if (queue_.empty())  // stopping_ && empty -> time to exit
                    return;
                t = std::move(queue_.front());
                queue_.pop_front();
            }
            t->run();  // outside the lock: workers run concurrently
        }
    }

    // Push a fully-built task. The accept/throw contract lives here in one
    // place: guards accepting_ under mtx_, then queues + notifies.
    void enqueue(std::unique_ptr<task> t) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!accepting_)
            throw std::runtime_error("thread_pool: submit/post on stopped pool");
        queue_.push_back(std::move(t));
        cv_.notify_one();
    }

    // cancel=false: drain (destructor). cancel=true: purge pending submits so
    // their futures become broken_promise, then drain remaining posts.
    // Idempotent: accepting_ goes false once, so a second call (e.g. stop()
    // then destructor) is a no-op — no double join.
    void shutdown(bool cancel) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (!accepting_)
                return;
            accepting_ = false;
            stopping_ = true;
            if (cancel) {
                // Erase pending submits. Pop and purge both take mtx_, so a task
                // a worker already popped is "running" (finishes), and anything
                // still in the queue here is destroyed -> broken_promise. Posts
                // (cancellable=false) stay for the workers to drain.
                auto it = std::remove_if(queue_.begin(), queue_.end(),
                                         [](const std::unique_ptr<task>& t) {
                                             return t->cancellable;
                                         });
                queue_.erase(it, queue_.end());
            }
        }
        cv_.notify_all();  // wake workers so they can exit / drain
        for (auto& t : threads_)
            if (t.joinable())
                t.join();
    }

    // Read the current error handler (copy-on-write atomic shared_ptr).
    std::shared_ptr<const error_handler> current_error_handler() const {
        return std::atomic_load(&error_handler_);
    }

    std::deque<std::unique_ptr<task>> queue_;
    std::mutex mtx_;      // guards queue_, accepting_, stopping_
    std::condition_variable cv_;
    bool accepting_ = true;  // closed once shutdown() begins
    bool stopping_ = false;  // workers exit when set AND queue empty
    std::vector<std::thread> threads_;
    std::shared_ptr<const error_handler> error_handler_;
};

} // namespace threadpool
