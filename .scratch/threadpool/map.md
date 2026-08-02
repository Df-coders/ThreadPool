# Map: threadpool — 基于 asio 的通用线程池库

## Destination

一个可运行、经过测试的 **C++17 header-only 通用线程池库** `thread_pool.hpp`,基于 asio(header-only)。他人可 `#include` 后向池提交各种任务:

- 同步任务模型:`submit(callable, args...) → std::future<R>`;`post(callable, args...)` 即发即弃。
- 异常自动存入 future;`post` 默认 `std::terminate`,可注入错误处理器。
- 固定大小线程池(默认 `hardware_concurrency`);FIFO;允许嵌套提交(文档化死锁风险)。
- 析构排空已提交任务;`stop()` 取消 pending(future → broken_promise)。
- 交付:header-only + CMake INTERFACE target + 测试套件 + 消费者示例。

## Notes

- **本 effort 携带实现**——覆盖 wayfinder "只产出决策,不产交付物" 的默认。map 内包含实现类 ticket,终点是库能跑起来、测试全绿。
- 领域:同步任务线程池(非网络库)。C++17;asio header-only;MinGW g++ 15.1;CMake 3.28;Windows 11。
- **已锁定约束**(grilling 结论,勿轻易翻案):submit+post 合约、异常存 future、post 默认 terminate+可注入错误处理器、固定大小、FIFO、允许嵌套+文档化死锁风险、析构排空/stop 取消、header-only、C++17。
- 处理 ticket 时使用技能:/grilling、/domain-modeling、/prototype、/tdd。本地 tracker 约定见 `docs/agents/issue-tracker.md`。
- 每个 ticket 至多 100K token 一个 session 的量;一次 session 只解决一个 ticket(research 除外)。

## Decisions so far

<!-- 每行一个已关闭 ticket:名称(链接)— 一句话摘要 -->
- [依赖落地调研](issues/01-asio-dependency.md) — 推荐 standalone Asio 1.38.2 头文件包:纯 header-only、CMake 建 INTERFACE target 指向 asio/include;MinGW 需 `-lws2_32 -lmswsock` 与 `_WIN32_WINNT=0x0601`。

- [测试策略定稿](issues/04-test-strategy.md) — doctest v2.5.3 单头进 `third_party/doctest/`;13 项覆盖清单(单测 7 + 并发 3 + 生命周期 3,无压力测试不测死锁);`tests/` 子目录 + CTest,`async_utils.hpp` 提供超时轮询。

- [核心实现架构](issues/02-core-architecture.md) — io_context + work_guard + N×run;submit 用 shared_ptr<packaged_task> + lambda 捕获 + std::apply(支持 move-only/void);析构排空 / stop 取消(accepting_ + cancel_pending_ 两原子,幂等 shutdown);**关键发现**:asio 1.38.2 recycling allocator 在 MinGW 跨线程 post/run 下崩溃(thread_info_base.hpp:153 悬垂缓存指针),已加 `ASIO_DISABLE_SMALL_BLOCK_RECYCLING`(8/8 稳定),跨平台验证留 ticket 08。原型 `prototype/thread_pool_proto.cpp`。

- [API 与命名定稿](issues/03-api-and-naming.md) — 命名空间 `threadpool`、头 `include/thread_pool/thread_pool.hpp`;submit/post 完美转发 + 轻量 `enable_if`(is_invocable_v);错误处理器成员 `set_error_handler(std::function<void(std::exception_ptr)>)` 默认 terminate;可调用对象右值调用(支持 move-only/const/`&&`,拒绝 `&`/`const&`);构造 `explicit thread_pool(std::size_t n = hardware_concurrency())` 且 n==0→1。完整骨架见 ticket。

- [实现核心库](issues/05-implement-core.md) — `include/thread_pool/thread_pool.hpp` 已落地,严格按 03 骨架 + 02 接线;CMake 增 `thread_pool` INTERFACE target(交付要求之一)。**文档化不对称**:stop() 只取消 pending submit(broken_promise),已接受 post 照常排空(与测试策略第 5 项一致)。MinGW g++ 15.1 独立编译 + 11 项冒烟全 PASS。

- [实现测试套件](issues/06-implement-tests.md) — doctest v2.5.3 vendor 进 `third_party/doctest/`;`tests/` 13 用例 17 断言全绿(CTest 1/1);`-static` 修复运行时 DLL 遮蔽。**环境发现**:本机 PATH 上 Git 自带老 MinGW 运行时(`D:\Tools\Git\mingw64\bin`)遮蔽真正工具链(`D:\Tools\Mingw64\mingw64\bin`),新入口点二进制加载即 0xC0000139——测试 exe 静态链接运行时规避。

- [消费者示例 + README](issues/07-consumer-example.md) — `examples/example.cpp`(submit 结果/异常、post+错误处理器、并发加速、析构排空)+ `README.md`(API/线程数/关闭语义/嵌套死锁/CMake);`examples/` 接入 CMake;MINGW `-static` 提升到顶层 `add_link_options` 统一作用于 tests 与 example。雾区 README 项落定:**要,已交付**。

## Not yet specified

## Out of scope

- 网络 / 异步 I/O 功能(用户明确"不是网络库")。
- 任务优先级(已定 FIFO)。
- 动态线程伸缩(已定固定大小)。
- 公开 asio executor / strand 互操作(已选同步模型,非混合)。
- 单个任务的取消令牌 / cancellation(用户拍板)。
