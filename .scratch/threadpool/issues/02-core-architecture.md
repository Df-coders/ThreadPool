# 02 核心实现架构

Type: prototype
Status: resolved
Blocked by: 01

## Question

线程池的内部接线怎么设计?(基于 `asio::io_context` + N×run + work_guard)

关键点:

- 如何让 N 个工作线程在无任务时保持存活(work_guard 的创建/销毁时机,run() 的退出条件)。
- `submit` 如何把任意可调用对象包装成任务并接通 future(`std::packaged_task` / `std::promise` 的接线,支持 move-only 可调用对象与 void 返回值)。
- `post` 即发即弃的路径,以及错误处理器(默认 terminate)的钩子位置。
- 嵌套提交(任务内再 post/submit 到同一池)如何自然成立。
- 析构排空(drain)与 `stop()` 取消的实现:如何让 run() 在处理完队列后退出;取消时如何让等待中的 future → broken_promise。

产出:一个粗糙但**可运行**的 stub 库(不追求完整正确性),作为讨论与 API 定稿的基准;stub 代码链接到本 ticket。阻塞于 依赖落地调研。

## Answer

2026-08-02,通过 prototype(HITL,grilling 问答 + 受控实验)敲定。原型资产:`prototype/thread_pool_proto.cpp`(13 项行为全过,`ASIO_DISABLE_SMALL_BLOCK_RECYCLING` 下 8/8 稳定)。

### 锁定架构决策

1. **核心机制**:`asio::io_context` + `asio::make_work_guard(io_)` + N 个线程各调 `io_.run()`。work_guard 让空闲线程保持存活;`work_.reset()` 后队列排空、`run()` 退出。
2. **submit 接线**:任意可调用对象 + 参数经 lambda 捕获(`f` 与 `std::make_tuple(args...)` 按值捕获,支持 move-only)+ `std::apply(std::move(f), std::move(args))`,包进 `std::make_shared<std::packaged_task<R()>>`,`get_future()` 返回;处理器 lambda 捕获 `this` + shared_ptr。异常由 packaged_task 自动存入 future;void / move-only / 完美转发全部支持。
3. **post 接线**:fire-and-forget,处理器内 try/catch → 注入错误处理器(默认 `std::terminate`);处理器捕获 `this`(需在池存活期内执行,由 join 保证)。
4. **嵌套提交**:任务内再 submit/post 到同池天然成立(io_context reentrant);阻塞等待未调度 future 的死锁风险文档化,不测死锁。
5. **关闭语义**:
   - 两个原子:`accepting_`(是否收新任务)与 `cancel_pending_`(是否取消待执行)。
   - 析构 = 排空:`accepting_=false`、`cancel_pending_=false`,reset work + join → 已提交任务跑完。
   - `stop()` = 取消:`accepting_=false`、`cancel_pending_=true`,reset work + join → 未开始的处理器 no-op,packaged_task 销毁 → future broken_promise;正在跑的跑完。
   - **幂等 shutdown**:用 `accepting_.exchange(false)` 的返回值判重,避免 stop 后再析构二次 join(原型曾因此抛 `system_error: Invalid argument`)。
   - stop 后再 submit/post 抛异常。
   - 取消语义的边界:`cancel_pending_` 翻转瞬间已开始执行的任务视为"正在跑";时序敏感的取消是 best-effort(测试需确定性时序——运行中任务睡着时翻标志)。
   - submit/stop 之间用 `std::mutex` 串行化,防提交与关闭竞态。

### 关键发现(影响真实库,必须处理)

**asio 1.38.2 的 recycling allocator 在 MinGW g++ 15.1(winpthreads)下跨线程 post/run 崩溃**:
- 症状:间歇性段错误(≥2 worker + 每轮新建 io_context/线程 + worker 跑过任务;1 worker / 持久 io_context / 裸 asio / 纯 std::thread 均稳定),优化级别随机翻转,gdb 抓不到。
- 定位:异常地址在 `detail/thread_info_base.hpp:153`;全局追踪检测器确认缓存槽位持有**已释放指针**(悬垂缓存指针)。
- 排除:双重释放、缓存持用中 chunk、线程退出需时间。属**时序敏感数据竞争**。
- 性质:asio 回收分配器线程本地缓存与多 worker teardown 的竞争(可能涉及 winpthreads TLS),**非本线程池代码问题**。
- 处置:在 asio CMake target 定义 `ASIO_DISABLE_SMALL_BLOCK_RECYCLING`(已实证 8/8 稳定;已在 `CMakeLists.txt` 落实并注释)。是否 MinGW 专属 → 见 ticket 08 回收分配器跨平台验证。
- 附带:asio 自带 `asio::thread_pool` 在本环境构造即抛 10045(独立问题,不影响本项目,更佐证自建方案)。

### 阻塞解除

解除对 依赖落地调研 的阻塞;API 与命名定稿 与 实现核心库 解除阻塞,可认领。
