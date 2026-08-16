# 01 — Swap thread pool backend to pure C++17 standard library

**What to build:** The thread pool runs entirely on the C++17 standard library
(`std::thread` / `std::mutex` / `std::condition_variable` / `std::deque`) while
keeping the exact same public API and behavior contract — `submit` returns
futures with exceptions captured, `post` fires-and-forgets through the error
handler, the destructor drains, and `stop()` cancels pending submits
(`broken_promise`) while draining accepted posts. The existing test suite passes
unchanged, proving the behavior is intact.

**Blocked by:** None — can start immediately.

**Status:** resolved

- [x] The pool no longer includes any Asio header; only the C++17 standard library.
- [x] All 14 test cases / 19 assertions pass with `tests/` unchanged.
- [x] Behavior contract intact: submit→future + exceptions captured; post→error handler (default `std::terminate`); `stop()` cancels pending submits / drains posts; destructor drains; submit/post after `stop()` throw `std::runtime_error`; idempotent shutdown; move-only + rvalue invocation.
- [x] State protected by a single mutex; error handler via copy-on-write atomic shared_ptr.

## Answer

2026-08-16 完成。头文件重写为纯 std 后端（mutex+condvar+deque、`unique_ptr<task>`
类型擦除、`cancellable` 清扫式取消、幂等关闭），公开 API 不变。现有 tests 一行不改
14/14 全绿；`-Wall -Wextra` + 仅标准库的最小消费者独立编译通过（零依赖实证）。
实现细节与偏差修正见会话记录（task 非 aggregate 需显式构造、`<algorithm>` 缺失、
成员函数 `error_handler()` 遮蔽类型别名 `error_handler`）。
