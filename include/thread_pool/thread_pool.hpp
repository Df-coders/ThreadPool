// ============================================================================
// threadpool：基于 C++17 标准库的 header-only 线程池。
//
//   namespace threadpool { class thread_pool; }
//
// 固定大小的 worker 线程池，核心是 mutex + condition_variable 任务队列。
//
//   - submit(f, args...) -> std::future<R>   （任务异常存进 future）
//   - post(f, args...) 发后即忘（fire-and-forget）  （任务异常交给错误处理器）
//   - 允许向同一个池嵌套投递任务（死锁风险已在文档中说明）
//   - 析构函数排空待完成任务；stop() 取消尚未开始的 submit 任务
//   - 可调用对象以右值方式调用：支持 move-only 以及 const / && 限定的
//     operator()；如果可调用对象的 operator() 只能以左值调用
//     （& / const& 限定），则是编译错误
//
// 零第三方依赖 —— 只用 C++17 标准库。原先的 standalone-Asio 后端已按
// docs/adr/0001-pure-std-threadpool-backend.md 替换。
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
    // 固定大小的线程池；n == 0 会被改成 1（平台探测不到时 hardware_concurrency()
    // 可能返回 0）。默认值就是 hardware_concurrency() 的结果。
    explicit thread_pool(std::size_t n = std::thread::hardware_concurrency()) {
        if (n == 0)
            n = 1;
        threads_.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            threads_.emplace_back([this] { worker_loop(); });
    }

    // 排空待完成的任务（让它们全部执行完），然后等待（join）所有 worker 线程结束。
    ~thread_pool() { shutdown(/*cancel=*/false); }

    thread_pool(const thread_pool&) = delete;
    thread_pool& operator=(const thread_pool&) = delete;

    // 提交一个任务；返回 std::future<R>。任务抛出的异常会存进这个 future。
    // 在 stop() 之后再调用会抛出 std::runtime_error。
    //
    // 可调用对象和参数按值捕获（支持 move-only），并通过
    // std::apply(std::move(f), ...) 以右值方式调用可调用对象。
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

        // packaged_task 持有（可能只能移动的）可调用对象，并接通 future：
        // 调用它就会执行任务，任务抛出的任何异常都会存进返回的 future
        // 读取的那块共享状态里。
        auto pt = std::make_shared<std::packaged_task<R()>>(
            [f = std::forward<F>(f),
             args = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
                return std::apply(std::move(f), std::move(args));
            });
        std::future<R> fut = pt->get_future();

        enqueue(std::make_unique<submit_task<R>>(std::move(pt)));
        return fut;
    }

    // 投递一个“发后即忘”（fire-and-forget）任务。任务异常交给错误处理器
    // （set_error_handler）；默认处理器是 std::terminate。
    // 在 stop() 之后再调用会抛出 std::runtime_error。
    //
    // 与 submit 不同，队列中等待的 post 任务不会被 stop() 取消 —— 已经接收的
    // “发后即忘”任务会被排空、执行完。
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    void post(F&& f, Args&&... args) {
        // 把可调用对象和参数按值绑定（支持 move-only）；用户的可调用对象
        // 通过 std::apply(std::move(f), ...) 以右值方式调用。
        auto bound = [f = std::forward<F>(f),
                      args = std::make_tuple(std::forward<Args>(args)...)]() mutable {
            std::apply(std::move(f), std::move(args));
        };
        enqueue(std::make_unique<post_task<decltype(bound)>>(this, std::move(bound)));
    }

    // 取消尚未开始的 submit 任务：对应的 future 会变成 broken_promise；
    // 已经在运行的任务会执行完。幂等（重复调用、或之后从析构函数调用都安全）。
    // 调用 stop() 之后，submit/post 会抛异常。
    void stop() { shutdown(/*cancel=*/true); }

    // 设置 post() 任务抛异常时调用的处理器；默认是 std::terminate。
    // 线程安全：可以与正在运行的任务并发调用 —— 抛异常的任务要么看到旧处理器、
    // 要么看到新处理器（基于 atomic shared_ptr 的写时复制），绝不会看到
    // 被撕裂的半成品状态。
    void set_error_handler(std::function<void(std::exception_ptr)> h) {
        std::atomic_store(&error_handler_,
                          std::make_shared<const error_handler>(std::move(h)));
    }

private:
    using error_handler = std::function<void(std::exception_ptr)>;

    // --- 任务类型 --------------------------------------------------------
    // 类型擦除的、只能移动的任务。队列在任何时刻只拥有其中一个（unique_ptr）；
    // worker 把它移出队列，并在锁外执行。
    // `cancellable` 区分 submit（stop 时清扫）与 post（排空执行）。
    struct task {
        explicit task(bool canc) : cancellable(canc) {}
        bool cancellable;
        virtual ~task() = default;
        virtual void run() = 0;
    };

    // submit 任务：持有接通 future 的 packaged_task。如果还没调用它就被销毁，
    // 承诺就会被打破（future -> broken_promise）。
    template <typename R>
    struct submit_task : task {
        explicit submit_task(std::shared_ptr<std::packaged_task<R()>> pt)
            : task{/*cancellable=*/true}, pt_(std::move(pt)) {}
        void run() override { (*pt_)(); }  // packaged_task 会接住异常（存入共享状态）
        std::shared_ptr<std::packaged_task<R()>> pt_;
    };

    // post 任务：按值持有绑定好的可调用对象（支持 move-only），并持有
    // 所属线程池的指针，在运行任务时读取它当前的错误处理器。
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

    // --- 核心 ------------------------------------------------------------
    // worker 循环：等待任务或关闭信号；只有当 stopping_ 为真且队列为空时才退出
    // （这样析构时的排空和 stop() 的排空都能完成）。
    void worker_loop() {
        for (;;) {
            std::unique_ptr<task> t;
            {
                std::unique_lock<std::mutex> lk(mtx_);
                cv_.wait(lk, [&] { return stopping_ || !queue_.empty(); });
                if (queue_.empty())  // stopping_ 且队列为空 -> 该退出了
                    return;
                t = std::move(queue_.front());
                queue_.pop_front();
            }
            t->run();  // 在锁外执行：多个 worker 可以并发运行
        }
    }

    // 把一个构造好的任务压入队列。接收/抛异常的约定都集中在这一处：
    // 在 mtx_ 保护下检查 accepting_，然后入队并通知。
    void enqueue(std::unique_ptr<task> t) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!accepting_)
            throw std::runtime_error("thread_pool: submit/post on stopped pool");
        queue_.push_back(std::move(t));
        cv_.notify_one();
    }

    // cancel=false：排空（析构函数用）。cancel=true：清扫尚未开始的 submit
    // 任务，让它们的 future 变成 broken_promise，然后排空剩下的 post 任务。
    // 幂等：accepting_ 只会从 true 变成 false 一次，所以第二次调用（例如先
    // stop() 再析构）是空操作 —— 不会重复 join。
    void shutdown(bool cancel) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (!accepting_)
                return;
            accepting_ = false;
            stopping_ = true;
            if (cancel) {
                // 删除队列中尚未开始的 submit 任务。弹出任务和清扫都持有 mtx_，
                // 所以已经被 worker 弹出的任务算“正在运行”（会执行完），而此刻
                // 仍留在队列中的可取消任务会被销毁 -> broken_promise。post 任务
                // （cancellable=false）保留下来，交给 worker 排空。
                auto it = std::remove_if(queue_.begin(), queue_.end(),
                                         [](const std::unique_ptr<task>& t) {
                                             return t->cancellable;
                                         });
                queue_.erase(it, queue_.end());
            }
        }
        cv_.notify_all();  // 叫醒所有 worker，让它们可以退出或继续排空
        for (auto& t : threads_)
            if (t.joinable())
                t.join();
    }

    // 读取当前的错误处理器（基于 atomic shared_ptr 的写时复制）。
    std::shared_ptr<const error_handler> current_error_handler() const {
        return std::atomic_load(&error_handler_);
    }

    std::deque<std::unique_ptr<task>> queue_;
    std::mutex mtx_;      // 保护 queue_、accepting_、stopping_
    std::condition_variable cv_;
    bool accepting_ = true;  // shutdown() 一开始就会把它置为 false，不再接收新任务
    bool stopping_ = false;  // 该标志为 true 且队列为空时，worker 退出
    std::vector<std::thread> threads_;
    std::shared_ptr<const error_handler> error_handler_;
};

} // namespace threadpool
