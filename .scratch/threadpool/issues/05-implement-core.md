# 05 实现核心库

Type: task
Status: resolved
Blocked by: 02, 03

## Question

按 核心实现架构 的架构决策 + API 与命名定稿 的锁定 API,实现 `include/thread_pool/thread_pool.hpp`(header-only, C++17)。

包含:

- `submit` / `post` 及错误处理、嵌套提交、析构排空 / `stop()` 取消(future → broken_promise)。
- 依赖落地调研 选定的 asio 接入方式。
- 可单独编译通过。

产出:核心库头文件。阻塞于 核心实现架构 与 API 与命名定稿。

## Answer

2026-08-02 完成实现并验证。实现类 ticket(AFK,agent 独立驱动)。

### 产出

- **`include/thread_pool/thread_pool.hpp`**(新增):`namespace threadpool::thread_pool`,header-only C++17,严格按 API 与命名定稿 的锁定骨架 + 核心实现架构 的接线实现:
  - `submit(f, args...) → std::future<R>`:shared_ptr<packaged_task<R()>> + lambda 捕获 + `std::apply(std::move(f), std::move(args))`;完美转发、支持 move-only/void;异常自动存 future;stop 后抛 `runtime_error`。
  - `post(f, args...) → void`:即发即弃;任务异常 → 错误处理器(默认 `std::terminate`);stop 后抛 `runtime_error`。
  - 轻量 `enable_if`(`is_invocable_v<decay_t<F>, decay_t<Args>...>`)约束两模板。
  - 可调用对象**右值调用**:支持 move-only/const/`&&`-qualified;仅左值 `&`/`const&`-qualified 编译期报错(头内文档注明)。
  - `set_error_handler(std::function<void(std::exception_ptr)>)`;注释注明非线程安全(设置须先于可能抛异常的任务,不在任务并发中调用)。
  - 构造 `explicit thread_pool(std::size_t n = hardware_concurrency())`,`n==0` 钳制为 1。
  - 析构排空;`stop()` 幂等取消 pending submit → broken_promise,正在跑的跑完;`accepting_`/`cancel_pending_` 两原子 + `mtx_` 串行化提交与关闭。
  - **文档化的不对称**:stop() 只取消 pending submit(broken_promise),已接受的 post 照常排空执行(与 核心实现架构/测试策略 已验证行为一致,测试清单第 5 项依赖此语义)。
- **`CMakeLists.txt`**:新增 `thread_pool` INTERFACE target(include 指向 `include/`,链接 `asio`);交付要求的 "header-only + CMake INTERFACE target" 落定。

### 验证

- MinGW g++ 15.1 独立编译(`-I include -I third_party/asio-1.38.2 -DASIO_STANDALONE -DASIO_DISABLE_SMALL_BLOCK_RECYCLING -D_WIN32_WINNT=0x0601 -DNOMINMAX -lws2_32 -lmswsock -pthread`)通过。
- 11 项冒烟(临时文件,已清理,非正式测试套件——那是 06 的产出):submit 返回值 / 异常存 future / void / move-only / post 排空 / post 错误处理器 / 嵌套提交 / 析构排空 / stop→broken_promise / stop 后 submit+post 抛异常 / pool(0) 钳制——**全部 PASS**。
- `cmake -S . -B build -G Ninja` 配置成功,构建无碍。

### 阻塞解除

解除对 实现测试套件 与 消费者示例 + README 的阻塞,可认领。
