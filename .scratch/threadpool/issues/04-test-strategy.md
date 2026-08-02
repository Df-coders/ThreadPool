# 04 测试策略定稿

Type: grilling
Status: resolved

## Question

测试策略怎么定?

- 测试框架选型:doctest 单头文件 vs 自制轻量 harness(网络可用,可下载 doctest;MinGW 下需确认能编译)。
- 必测场景清单:
  - 单测:`submit` 返回值 / 异常存入 future、void 返回、move-only 可调用对象、`post` 错误处理器触发。
  - 并发:多线程同时提交、嵌套提交(任务内再提交)、死锁风险场景(阻塞等待未调度 future 的文档化行为)。
  - 生命周期:析构排空、`stop()` 取消 → broken_promise、stop 后再 submit 抛异常。
- CMake 中测试的接入方式(CTest)。

产出:锁定的测试框架 + 测试清单,供实现测试套件直接照做。

## Answer

已通过 grilling 与用户敲定(2026-08-02):

1. **测试框架**:doctest v2.5.3 单头文件,下载 `doctest.h` 进 `third_party/doctest/`,零构建零链接,MinGW 直接编译。
2. **覆盖清单(13 项,不含压力测试,不测死锁)**:
   - 单测 1-7:`submit` 非 void 返回值、异常存入 future、void 返回、move-only 可调用对象/参数、`submit` 参数完美转发、`post` 执行、`post` 注入错误处理器被调用(默认 terminate 不测)。
   - 并发 8-10:多线程同时 submit/post 线程安全、嵌套提交(不阻塞等待模式,避开死锁)、并行加速验证(wall-clock < 串行)。
   - 生命周期 11-13:析构排空、`stop()` 取消 → future broken_promise + 正在跑的跑完、stop 后再 submit 抛异常。
   - 死锁本身不测(会 hang);MinGW 下 TSan 不可用,线程安全靠行为正确性验证。
3. **CMake/CTest 接入**:顶层 `enable_testing()` + `add_subdirectory(tests)`;`tests/` 独立 CMakeLists,`add_executable(thread_pool_tests)` 链接 `thread_pool` INTERFACE target;doctest 配置 `#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` 放 `tests/main.cpp`;断言用例分散 `test_*.cpp`;异步断言 helper `wait_until(pred, timeout)` 放 `tests/async_utils.hpp`;`add_test(NAME thread_pool_tests ...)` 注册 CTest;单测 `--test-case="..."` 过滤运行。
