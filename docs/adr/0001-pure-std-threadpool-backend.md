# ADR-0001: 线程池后端改为纯 C++17 标准库

- **日期**: 2026-08-16
- **状态**: 已采纳
- **翻案对象**: `.scratch/threadpool/` 已锁的「核心实现架构」——`asio::io_context` +
  work_guard 后端（issue 02-core-architecture）。

## 背景

v1 的 `thread_pool.hpp` 跑在 vendored standalone Asio 1.38.2 上（`io_context` +
`executor_work_guard` + N×`run()`）。动机是零第三方依赖 + 理解底层调度机制；
Asio 的 executor 模型对纯 std 重写无可借鉴之处。

## 决策

`thread_pool.hpp` 后端整体替换为纯标准库原语，**公开 API 与行为契约不变**
（换心不换壳）：

- `std::mutex` + `std::condition_variable` + `std::deque` 任务队列（教科书式生产者-消费者）。
- 抽象基类 `task` + `std::unique_ptr` 类型擦除，保留 move-only 可调用对象与右值调用契约。
- 关闭语义改为**清扫式取消**：单队列 + `cancellable` 标志；`stop()` 在锁内清扫 pending
  submit（packaged_task 析构 → future broken_promise），post 排空。析构照旧排空。
- 仓库删除 Asio：`third_party/asio-1.38.2/`、CMake `asio` target 与
  `ASIO_DISABLE_SMALL_BLOCK_RECYCLING` 补丁一并移除。

## 后果

**正面**：
- 零第三方依赖，单头可分发的库；`#include` 即用。
- 消除 Asio 在 MinGW/winpthreads 下的 recycling allocator 崩溃这一类环境特定问题，
  及配套的编译定义补丁。
- 调度内核完全自控，行为透明，服务于「理解底层」目标。

**负面 / 需注意**：
- 自研队列的性能特性与 Asio 不同（mutex 竞争），但固定大小线程池 + 无界队列负载下
  通常可接受；无锁化留作后续更进阶的方向（见 `.scratch/threadpool-std/spec.md` Out of scope）。
- Asio 版的关闭语义边界（「翻转瞬间已在跑的算正在跑」）由清扫式取消重新论证：
  pop 与清扫在同一 mutex 下互斥，构成「每任务恰好归属一处」不变量。
- 平台验证范围维持 MinGW g++ 15.1 + Windows 11（纯 std 实现可移植，但不宣称 MSVC/Linux 验证）。
