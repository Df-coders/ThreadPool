# 08 回收分配器跨平台验证

Type: research
Status: open

## Question

asio 1.38.2 的 thread-local small-block recycling allocator 崩溃是否 MinGW 专属?

背景(核心实现架构 ticket 已确证):MinGW g++ 15.1(winpthreads)+ asio 1.38.2 下,跨线程 post/run(≥2 worker + 每轮新建 io_context/线程 + worker 跑过任务)导致 `detail/thread_info_base.hpp:153` 间歇性段错误——每线程回收缓存的 `reusable_memory_` 持有已释放指针。加 `ASIO_DISABLE_SMALL_BLOCK_RECYCLING` 后完全稳定。项目已采用该宏。

需要调查的事实:

- 在 Linux(g++/clang)上,同样的 io_context 线程池模式(每轮新建 io_context + 2 worker + 跑任务,数千轮)是否也触发该崩溃?
- 在 MSVC(x64)上是否触发?
- asio 更新版本(如 1.40.x,若有)是否修复?有无相关 upstream issue / 修复 commit?
- 若确认仅 MinGW/winpthreads 触发,则宏可保留为本项目固定决策;若其他平台也触发,考虑向 asio 报 issue 或升级版本。

产出:一份跨平台对照结论 + 处置建议。**不改动本项目的 `ASIO_DISABLE_SMALL_BLOCK_RECYCLING` 决策**(除非有充分理由)。
