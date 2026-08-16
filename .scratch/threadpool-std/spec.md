# Spec: threadpool-std — 纯 C++17 std::thread 后端线程池

## Problem Statement

现在的线程池跑在 vendored standalone Asio 上（`io_context`/executor 模型）。用户想要一个**零第三方依赖**、仅 C++17 标准库的线程池，并且通过亲手实现调度内核**理解底层**——mutex/条件变量/队列/关闭语义如何协作。Asio 的架构对这次重写无可借鉴之处，需要把后端整体换成纯标准库原语，同时保持对外 API 与行为契约完全不变。

## Solution

提供同一个 `threadpool::thread_pool`（固定大小、header-only）：`submit` 返回 `std::future<R>`，`post` 即发即弃，`stop()` 取消 pending submit 而 post 照常排空，析构排空。底层改为 `std::mutex` + `std::condition_variable` + `std::deque` 任务队列、move-only 类型擦除任务、清扫式取消。对外契约一字不变，现有测试一行不改全部通过；仓库零第三方依赖。

## User Stories

1. As a library consumer, I want to submit a callable and get its result via `std::future`, so that I can run work asynchronously and await the outcome.
2. As a consumer, I want task exceptions captured into the future, so that the submitter never sees a crash and can handle failure at the call site.
3. As a consumer, I want void-returning tasks to work, so that side-effectful work needs no placeholder return value.
4. As a consumer, I want move-only callables and arguments supported, so that I can move resources (e.g. `unique_ptr`) into the pool without copying.
5. As a consumer, I want fire-and-forget posting, so that work with no result needs no future plumbing.
6. As a consumer, I want post exceptions routed to an injectable error handler (default `std::terminate`), so that async failures are observable.
7. As a consumer, I want a fixed-size pool defaulting to `hardware_concurrency`, so that I get a sensible worker count without tuning.
8. As a consumer, I want `n==0` clamped to 1, so that the pool is never dead-empty when the platform can't probe the core count.
9. As a consumer, I want FIFO task ordering, so that tasks execute in submission order.
10. As a consumer, I want nested submission to the same pool, so that a task can fan out subtasks.
11. As a consumer, I want the destructor to drain pending tasks, so that scope exit is a safe join point that loses nothing.
12. As a consumer, I want `stop()` to cancel pending submits (future → `broken_promise`) while running tasks finish and accepted posts drain, so that shutdown is prompt but not lossy.
13. As a consumer, I want submit/post after `stop()` to throw `std::runtime_error`, so that use-after-shutdown is caught.
14. As a consumer, I want `stop()` idempotent, so that calling it twice or after the destructor has closed the pool is safe.
15. As a consumer, I want callables invoked as rvalues (move-only / `&&`-qualified supported; `&`/`const&`-only rejected at compile time), so that the API is modern-C++ friendly.
16. As a consumer, I want a zero-dependency header-only library, so that adoption needs no third-party setup or vendoring.
17. As a maintainer, I want the internals transparent (mutex + condvar + deque, explicit ownership invariant), so that the scheduling and shutdown mechanics are learnable.

## Implementation Decisions

- **换心不换壳**：保留公开 API、命名空间与头文件位置，仅替换内部后端为纯标准库原语。
- **任务队列**：`std::mutex` + `std::condition_variable` + `std::deque`，教科书式生产者-消费者；worker 在锁内 wait、锁外执行任务（执行不持锁）。
- **任务存储**：抽象基类（`virtual run()` + `cancellable` 标志）+ `std::unique_ptr` 类型擦除，保留 move-only 与右值调用契约。
- **submit 任务**内部持 packaged_task（异常自动入 future）；**post 任务**按值持绑定可调用对象并持池引用，运行期读取错误处理器。
- **关闭语义**：单队列 + `cancellable` 标志区分 submit/post；`stop()` 在同一个 mutex 临界区内清扫 pending submit（→ `broken_promise`），post 留待 worker 排空；析构照旧排空。
- **所有权不变量**：任何时刻每个任务恰好归属「队列 / 某 worker 手里 / 清扫中」三处之一；worker 的 pop 与清扫在同一 mutex 下互斥，「已弹出的算正在跑，跑完」。
- **幂等关闭**：首次置位后短路，`stop()` 后析构不二次 join；`stop()` 后 submit/post 抛异常。
- **状态保护**：除错误处理器（copy-on-write atomic shared_ptr）外，所有状态由单一 mutex 保护，不用原子——简单透明、可读优先。
- **右值调用**：可调用对象经 `std::apply(std::move(f), ...)` 以右值调用，支持 move-only / const / `&&`，仅接受左值的为编译期错误。

## Testing Decisions

- **只测外部行为，不测实现细节**：全部通过公开 API 断言，不断言内部结构。
- **测试 seam 唯一且已有**：现有 tests/ 套件（doctest）从公开 API 覆盖完整行为契约——这就是最高也是唯一的 seam，无新增 seam 需求（已有 seam 优先，越少越好，理想数是一）。
- **回归基线**：现有 14 用例 / 19 断言**一行不改**全绿，即 spec 的验收标准。
- **并发正确性用行为验证**（MinGW 无 TSan）：`async_utils` 提供超时轮询；取消语义用 pool(1) 确定性时序（运行中任务占住唯一 worker，pending 必在队列中）。
- **先例**：`.scratch/threadpool/` effort 的测试策略（单测/并发/生命周期覆盖清单；无压力测试、不测死锁）。

## Out of Scope

- 无锁队列、工作窃取、任务优先级、动态线程伸缩、单任务取消令牌。
- 新增 API 或重设计（已定换心不换壳）。
- MSVC / Linux 平台验证（仅验证 MinGW g++ 15.1 + Windows 11）。
- 性能调优 / 基准。

## Further Notes

- 动机 = 理解底层 + 零第三方依赖（用户明确）。
- 难反转决定（换后端）单独记录于 ADR-0001，并显式翻案旧 effort 已锁定的 io_context 核心架构约束。
- 工具链：C++17、MinGW g++ 15.1、CMake 3.28、Windows 11。MinGW `-static` 链接选项是工具链 PATH 遮蔽问题的既有修复，与 Asio 无关，保留。
- 状态：已完成（2026-08-16），纸面为准产物，非事前规划。
