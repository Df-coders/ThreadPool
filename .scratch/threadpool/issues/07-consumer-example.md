# 07 消费者示例 + README

Type: task
Status: resolved
Blocked by: 05

## Question

实现消费者示例并写文档:

- `examples/example.cpp`:演示 `submit`(返回结果、异常)、`post`(即发即弃)、多任务并发、析构排空。
- `README.md`:API 概览、线程数配置、关闭语义、嵌套提交的死锁注意事项、CMake 接入方式。

产出:可运行的示例 + README。阻塞于 实现核心库。

## Answer

2026-08-02 完成实现并验证。实现类 ticket(AFK,agent 独立驱动)。README 需求(雾区"是否需要 README,倾向要")就此落定:**要,已交付**。

### 产出

- **`examples/example.cpp`**:消费者示例,演示 6 个场景:
  - `submit` 返回结果(`fut.get() == 42`)
  - `submit` 异常存入 future(`get()` 时捕获 "boom",提交线程不受污染)
  - `post` 即发即弃(10 个任务经 `stop()` 排空全跑完)
  - `post` 注入错误处理器(`set_error_handler` 收到 "post-boom")
  - 多任务并发加速(8×50ms:serial≈490ms vs pool≈120ms,~4x)
  - 析构排空(5/5 已提交任务在池销毁前跑完)
- **`README.md`**:API 概览(submit/post 对照表)、线程数配置(默认 hardware_concurrency、n==0→1)、关闭语义(析构排空 / stop 取消 submit→broken_promise / post 不取消照常排空 / stop 后提交抛异常)、嵌套提交死锁注意事项、错误处理(set_error_handler、默认 terminate)、CMake 接入 + 手动编译、要求(C++17、MinGW 需 `ASIO_DISABLE_SMALL_BLOCK_RECYCLING` + ws2_32/mswsock)。
- **`examples/CMakeLists.txt`** + 顶层 `add_subdirectory(examples)`:示例可构建运行。
- **重构**:MINGW `-static` 运行时修复从 `tests/CMakeLists.txt` 提升到顶层 `if(MINGW) add_link_options(-static) endif()`,tests 与 example 两个可执行目标统一受益、header-only 目标不受影响。

### 验证

- 示例编译链接通过,运行输出全部符合预期(见上 6 项)。
- `ctest --test-dir build`:1/1 通过(0.78s),套件保持全绿。

### 阻塞解除

07 为最后一个依赖链上的实现类 ticket;map 上剩余开放 ticket 仅 08(回收分配器跨平台验证,用户已指示跳过)。雾区 README 项已清。
