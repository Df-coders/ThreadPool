# 06 实现测试套件

Type: task
Status: resolved
Blocked by: 04, 05

## Question

按 测试策略定稿 锁定的框架与清单,实现 `tests/` 测试套件:

- 覆盖:返回值 / 异常存入 future、void、move-only、多线程并发提交、嵌套提交、析构排空、`stop()` 取消 → broken_promise、stop 后再 submit 抛异常、`post` 错误处理器。
- 接入 CTest,全部通过。

产出:测试套件,全绿。阻塞于 测试策略定稿 与 实现核心库。

## Answer

2026-08-02 完成实现并验证全绿。实现类 ticket(AFK,agent 独立驱动)。

### 产出

- **`third_party/doctest/doctest.h`**:doctest v2.5.3 单头已 vendor(官方 GitHub tag 归档,362KB,MIT)。
- **`tests/`**(全部新增):
  - `main.cpp` — `#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN`
  - `async_utils.hpp` — `tp_test::wait_until(pred, timeout)` 超时轮询(MingW 无 TSan,并发靠行为正确性验证,按 04 定稿)
  - `test_submit.cpp` — 单测 1-5:返回值 / 异常存 future / void / move-only / 参数转发
  - `test_post.cpp` — 单测 6-7:post 执行(经 stop 排空)/ 注入错误处理器被调用(默认 terminate 不测)
  - `test_concurrency.cpp` — 并发 8-10:8 线程 × 50 次并发 submit+post 线程安全 / 嵌套提交(不阻塞等待模式,避死锁)/ 并行加速验证
  - `test_lifecycle.cpp` — 生命周期 11-13:析构排空 / stop 取消 pending→broken_promise+正在跑的跑完 / stop 后 submit 抛异常
- **`tests/CMakeLists.txt`** + 顶层 `enable_testing()` + `add_subdirectory(tests)`:CTest 注册 `thread_pool_tests`,`--test-case` 过滤可用。

### 关键环境发现 + 修复(重要)

**运行时报 0xC0000139(STATUS_ENTRYPOINT_NOT_FOUND)**:本机 PATH 上存在**多个 MinGW 运行时**,Git 自带的 `D:\Tools\Git\mingw64\bin` 排在真正工具链 `D:\Tools\Mingw64\mingw64\bin` 之前。任何需要新入口点的二进制(doctest 的 thread_local → `_register_thread_local_exe_atexit_callback`、`__emutls_get_address`、`_gmtime64_s`)启动时加载到旧 DLL 即失败;纯 printf 的最小程序不触发。已实证:`PATH` 前置正确工具链后一切正常。
**修复**:`tests/CMakeLists.txt` 对测试目标加 `-static`(静态链接 libgcc/libstdc++/libwinpthread),exe 自包含、免疫运行时 DLL 遮蔽。隔离在测试目标;header-only 库本身不受影响。

### 验证

- `ctest --test-dir build`:1/1 通过(0.93s)。
- 直跑 `thread_pool_tests.exe`:**13/13 用例、17/17 断言全部 PASS**。
- 并行加速:serial=492ms vs parallel=119ms(~4x)。
- `--test-case="submit returns*"` 过滤:1 过 12 跳过,符合 04 定稿的过滤运行。

### 阻塞解除

解除对 消费者示例 + README 的阻塞;无新 ticket 浮现(README 需求仍在 map 雾区,由 07 处理)。
