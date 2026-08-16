# 02 — Remove Asio dependency and align docs

**What to build:** The repository ships with zero third-party dependencies and
documents the change. The vendored Asio and its build wiring are gone, the Asio
prototype is removed, the README reflects zero-dependency usage, and an ADR
records the backend swap as the hard-to-reverse decision it is.

**Blocked by:** 01 (the swap must be green before the dependency is removed, so
the build stays green at each step).

**Status:** resolved

- [x] Vendored Asio directory and the Asio prototype are deleted.
- [x] CMake no longer defines an Asio target or its compile definitions / Winsock links; MinGW `-static` retained.
- [x] README states zero-dependency usage (manual compile needs only the standard library).
- [x] ADR-0001 records the backend swap.
- [x] Build + tests still green after the cleanup.

## Answer

2026-08-16 完成。`third_party/asio-1.38.2/` 与 `prototype/` 删除；CMake 移除 asio
INTERFACE target（含 `ASIO_DISABLE_SMALL_BLOCK_RECYCLING` / Winsock 链接），`thread_pool`
target 不再 link asio，MinGW `-static` 保留；`docs/adr/0001-pure-std-threadpool-backend.md`
落地；README 改为零依赖说明（手动编译仅标准库）。清理后 tests 14/14 全绿、example 正常。
