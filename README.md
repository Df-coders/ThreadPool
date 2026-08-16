# thread_pool — 零依赖的 C++17 header-only 线程池

一个固定大小的通用任务线程池,仅依赖 C++17 标准库(`std::thread` / `std::mutex` / `std::condition_variable`)。零第三方依赖,仅一个头文件,`#include` 即用,向池提交任意可调用对象,同步取回结果或即发即弃。内部机制见 [ADR-0001](docs/adr/0001-pure-std-threadpool-backend.md)。

```cpp
threadpool::thread_pool pool(4);
auto fut = pool.submit([] { return 21 * 2; }); // 异步执行,返回 std::future<int>
std::printf("%d\n", fut.get());                // 42
```

## 特性

- **`submit(callable, args...) → std::future<R>`**:异步执行并返回 future;任务异常存入 future,`fut.get()` 时重抛,不会污染提交线程。
- **`post(callable, args...)`**:即发即弃;任务异常交给注入的错误处理器(默认 `std::terminate`)。
- **完美转发 + move-only**:支持 move-only 可调用对象与参数、void 返回、`const`/`&&`-qualified `operator()`(可调用对象以右值调用,仅接受左值的 `&`/`const&`-qualified 为编译期错误)。
- **固定大小**:默认 `hardware_concurrency()`,`n==0` 钳制为 1。
- **嵌套提交**:任务内可再向同池提交;死锁风险已文档化(见下)。
- **清晰的生命周期**:析构排空;`stop()` 取消 pending submit(future → `broken_promise`),正在跑的跑完。

## 要求

- C++17(仅标准库,零第三方依赖)

## CMake 接入

```cmake
add_subdirectory(path/to/thread_pool)   # 或把 CMakeLists.txt 并入你的工程
target_link_libraries(<your_target> PUBLIC thread_pool)
```

```cpp
#include <thread_pool/thread_pool.hpp>
```

`thread_pool` 是一个 `INTERFACE` target,自动携带 include 路径;无任何编译宏或额外链接需求。

### 不通过 CMake 手动编译

```bash
g++ -std=c++17 your.cpp -I include
```

## API 概览

```cpp
namespace threadpool {
class thread_pool {
public:
    explicit thread_pool(std::size_t n = std::thread::hardware_concurrency());
    ~thread_pool();  // 析构排空:已提交任务跑完后再 join

    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>;

    template <typename F, typename... Args,
              typename = std::enable_if_t<std::is_invocable_v<
                  std::decay_t<F>, std::decay_t<Args>...>>>
    void post(F&& f, Args&&... args);

    void stop();
    void set_error_handler(std::function<void(std::exception_ptr)> h);
};
}
```

### submit / post

| | `submit` | `post` |
|---|---|---|
| 语义 | 取回结果 | 即发即弃 |
| 返回 | `std::future<R>` | `void` |
| 任务异常 | 存入 future,`get()` 重抛 | 交给错误处理器(默认 `std::terminate`) |
| stop 后调用 | 抛 `std::runtime_error` | 抛 `std::runtime_error` |

### 线程数配置

构造函数 `thread_pool(std::size_t n)`:

- 默认 `std::thread::hardware_concurrency()`(逻辑核数)。
- `n==0` 钳制为 1(硬件探测失败时默认值可能为 0,避免创建无 worker 的死池)。

### 关闭语义

- **析构 = 排空**:不再接受新任务,已提交任务(含 post)全部跑完后 join 所有 worker。作用域退出即可安全等待全部完成。
- **`stop()` = 取消**:幂等,可重复调用(亦可在析构前显式调用)。
  - 未开始的 `submit` 任务被取消 → 对应 future 变 `broken_promise`(调用 `get()` 抛 `std::future_error`)。
  - 正在跑的任务跑完,结果正常交付。
  - **已接受的 `post` 不被取消**,照常排空执行(即发即弃,一旦入队即承诺执行)。
  - `stop()` 之后再 `submit`/`post` 抛 `std::runtime_error`。

### 错误处理

- `submit`:任务异常自动存入 future,提交线程不受影响;`fut.get()` 时重抛。
- `post`:默认任何异常触发 `std::terminate`。注入处理器后改由处理器接管:

```cpp
pool.set_error_handler([](std::exception_ptr ep) {
    try { std::rethrow_exception(ep); }
    catch (const std::exception& e) { /* 记录日志等 */ }
});
```

处理器在任务执行线程内、任务抛异常时被调用。`set_error_handler` 是线程安全的:可与任务并发调用,抛异常的任务看到的是旧或新处理器之一,不会读到撕裂状态(copy-on-write 的原子 shared_ptr)。

### 嵌套提交与死锁

任务内可再向**同一池** `submit`/`post`:worker 在锁外执行任务,任务向队列压入即被同池调度,天然允许。死锁风险:

> 若一个 worker 在任务内**阻塞等待**另一个尚未被调度的 future,且池内所有线程都被此类任务占满,则死锁。

安全模式:**只 `post` 内层任务、不阻塞等待**,或在池有富余线程时(如 4 线程只等 2 个内层 future)再阻塞等待。死锁本身不测(测试会挂起)。

## 示例与测试

- **示例**:`examples/example.cpp` — 演示 submit(结果/异常)、post(即发即弃/错误处理器)、多任务并发加速、析构排空。
- **测试**:`tests/` — doctest v2.5.3,14 个用例 19 断言(submit 6 + post 2 + 并发 3 + 生命周期 3),CTest 注册。

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure        # 测试
./build/examples/thread_pool_example.exe          # 示例
```
