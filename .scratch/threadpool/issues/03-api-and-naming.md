# 03 API 与命名定稿

Type: grilling
Status: resolved
Blocked by: 02

## Question

公开 API 的精确定稿:

- 命名空间(如 `threadpool`)与头文件名(`thread_pool.hpp`)。
- `submit` / `post` 的精确签名:参数形式(const& / && / perfect forwarding)、返回类型、`noexcept`、模板约束(C++17 无 concepts,用 SFINAE/`enable_if` 还是放宽)。
- 错误处理器注入形态:`post` 变体?构造参数?全局 setter?
- 构造函数签名(线程数、默认 `hardware_concurrency`)。
- 是否支持 const / ref-qualified 可调用对象。

产出:锁定的 API 声明(头文件骨架),供实现核心库直接照做。阻塞于 核心实现架构。

## Answer

2026-08-02 通过 grilling(与用户逐项问答)定稿。用户确认共享理解后记录。

### 锁定结论

| 决策项 | 结论 |
|---|---|
| 命名空间 | `threadpool` |
| 头文件 | `include/thread_pool/thread_pool.hpp`(include 为 `<thread_pool/thread_pool.hpp>`) |
| 类名 | `thread_pool` |
| `submit` | 完美转发 → `std::future<R>`;异常存 future;非 noexcept(stop 后抛 `std::runtime_error`) |
| `post` | 完美转发 → `void`;即发即弃;任务异常交给错误处理器 |
| 错误处理器 | 成员 `set_error_handler(std::function<void(std::exception_ptr)>)`;默认 `std::terminate` |
| 调用方式 | 右值调用 `std::apply(std::move(f), std::move(args))`;支持 move-only、const、`&&`-qualified;仅左值 `&`/`const&`-qualified 编译期报错(文档注明) |
| 模板约束 | 轻量 `enable_if`:两模板参数 `is_invocable_v<std::decay_t<F>, std::decay_t<Args>...>` |
| 构造函数 | `explicit thread_pool(std::size_t n = std::thread::hardware_concurrency())`;`n==0` 钳制为 1(硬件探测失败不崩) |
| 生命周期 | 析构排空;`stop()` 取消 pending → broken_promise;幂等;stop 后 submit/post 抛异常 |

### 锁定 API 骨架(供 实现核心库 直接照做)

```cpp
// include/thread_pool/thread_pool.hpp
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

namespace threadpool {

class thread_pool {
public:
    // 固定大小;n==0 钳制为 1;默认 hardware_concurrency()。
    explicit thread_pool(std::size_t n = std::thread::hardware_concurrency());

    ~thread_pool();                       // 析构排空:已提交任务跑完
    thread_pool(const thread_pool&) = delete;
    thread_pool& operator=(const thread_pool&) = delete;

    // 返回 std::future<R>;异常自动存入 future;stop 后调用抛 runtime_error。
    // 可调用对象以右值调用:支持 move-only / const / &&-qualified,
    // 仅左值 &/const&-qualified 的 operator() 编译期报错。
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>;

    // 即发即弃;任务异常交给错误处理器(默认 std::terminate);stop 后调用抛 runtime_error。
    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    void post(F&& f, Args&&... args);

    // 取消 pending:未开始的 future → broken_promise;正在跑的跑完;幂等(可重复调用)。
    void stop();

    // post 任务异常处理器;默认 std::terminate。
    void set_error_handler(std::function<void(std::exception_ptr)> h);
};

} // namespace threadpool
```

### 阻塞解除

解除对 实现核心库 的阻塞,可认领。
