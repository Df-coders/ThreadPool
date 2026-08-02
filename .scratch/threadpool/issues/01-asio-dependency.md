# 01 依赖落地调研

Type: research
Status: resolved

## Question

MinGW-w64 g++ 15.1 + C++17 + Windows 下,获取 asio(header-only)的最省事、最可靠路径是哪条?

候选:

1. **standalone Asio**(think-async.com 发布的独立 asio 头文件包)——与 Boost.Asio 同源,header-only,无需编译 boost。
2. **Boost 头文件 tarball**(下载 `boost_1_xxx.tar.bz2` 只取头文件)——asio 在 boost 里同样是 header-only。
3. **vcpkg**(`vcpkg install boost-asio`,mingw triplet)。

需要调查的事实:

- 各路径的当前最新版本、下载体积、落地步骤。
- MinGW g++ 下的已知坑(如 `_WIN32_WINNT` 宏、`BOOST_ASIO_HAS_*` 特性宏、posix 线程模型、`NOMINMAX`)。
- 各路径对 "header-only + CMake INTERFACE target" 的友好度。

产出:推荐一条路径 + 具体落地步骤(下载地址、解压位置、CMake 里如何引用),供实现类 ticket 直接照做。**决策留在用户**:调研结果给出推荐,用户确认后再执行安装。

## Answer

调研日期:2026-08-02。think-async.com 与多个域名被本环境的 WebFetch 网络策略拦截,经官方 GitHub 仓库(chriskohlhoff/asio)、boost.org / boost-announce 邮件列表、vcpkg 官方文档与 issue 交叉核对。

### 三条路径对比

| 路径 | 最新版本 | 下载地址 | 体积 | 落地步骤 | MinGW 坑 | CMake 友好度 |
|---|---|---|---|---|---|---|
| **1. standalone Asio** | **1.38.2**(2026-07-19;Arch/MSYS2 等包管理器停在 1.38.0) | think-async 下载页 https://think-async.com/Asio/Download.html(SF 直链 `https://downloads.sourceforge.net/asio/asio/asio-1.38.2.tar.bz2`);GitHub tag 归档 `https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-38-2.tar.gz` | 压缩 ~2.9 MB(1.38.0 归档实测 2,890,996 B);纯头文件安装 ~5 MB | 下载 → 解压到 `third_party/asio-1.38.2` → include 指向 `<解压>/include`(think-async tarball 布局)或 `<解压>/asio/include`(GitHub archive 布局)→ CMake 建 `INTERFACE` target | 需 `-lws2_32 -lmswsock`;建议定义 `_WIN32_WINNT=0x0601` | **最佳**:纯头文件、零编译、约 4 行 INTERFACE target |
| **2. Boost 头文件 tarball** | **1.91.0**(2026-04-22;1.92.0 计划 2026-08-12,当日尚未发布) | `https://archives.boost.io/release/1.91.0/source/boost_1_91_0.tar.bz2`(SourceForge 镜像亦可) | **~1 GB 压缩**(Boost 邮件列表:仅捆绑的 Node.js 模块 ≈100 MB ≈ tarball 的 ~10%);解压 ~1.5-2 GB | 下载 → 解压 → include 指向 `<boost_root>`(`#include <boost/asio.hpp>`,命名空间 `boost::asio`)→ `find_package(Boost COMPONENTS asio)` | 同上;宏前缀变 `BOOST_ASIO_*` | 差:为一个 header-only 库扛 ~1 GB 包裹,纯属浪费 |
| **3. vcpkg** | `boost-asio` port(随 vcpkg,内含 asio 1.38.x) | `vcpkg install boost-asio --triplet=x64-mingw-static` | vcpkg 本体 clone ~80-150 MB;boost-asio 会拉起一串 header-only `boost-*` 依赖端口 | clone vcpkg → `bootstrap-vcpkg.bat` → `vcpkg install boost-asio --triplet=x64-mingw-static --host-triplet=x64-mingw-static` → CMake 挂 vcpkg toolchain file | 必须用 `x64-mingw-*` 双 triplet;g++ 必须在 PATH 上供 b2(gcc toolset)使用;`boost-build` bootstrap 有已知失败(MSVC 相关 issue 可见) | 差:整个项目耦合 vcpkg toolchain,对单头文件库过重 |

### 推荐:**路径 1 — standalone Asio(asio-1.38.2 头文件包)**

理由:
- **体积与复杂度最小**:~3 MB 下载、纯头文件零编译;无 Boost 工具链、无 b2、无 vcpkg。
- **与项目需求完全一致**:项目锁定 "asio header-only",standalone 即 `asio::` 命名空间,`asio::io_context` + `asio::thread_pool` 开箱即用。
- **CMake 集成最省事**:一个 `INTERFACE` target 即可,不污染全局 toolchain。
- 三条路径在 MinGW 下的坑(winsock 链接、`_WIN32_WINNT`)完全相同,选路径 1 只是砍掉所有多余环节,不损失任何能力。

### 推荐落地步骤(供实现者照做)

1. 下载(版本锁定,避开 SourceForge 重定向):
   ```
   curl -L -o asio-1-38-2.tar.gz https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-38-2.tar.gz
   ```
   (等价官方 think-async 分发:`https://downloads.sourceforge.net/asio/asio/asio-1.38.2.tar.bz2`)
2. 解压并只保留头文件(建议把 `include/` vendor 进仓库,构建时无网络依赖):
   ```
   mkdir -p third_party
   tar -xzf asio-1-38-2.tar.gz -C third_party
   # GitHub archive 布局:头文件在 third_party/asio-asio-1-38-2/asio/include
   # think-async tarball 布局:头文件在 third_party/asio-1.38.2/include
   ```
3. CMake 建立 INTERFACE target:
   ```cmake
   add_library(asio INTERFACE)
   target_include_directories(asio INTERFACE
       "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio-asio-1-38-2/asio/include")
   target_compile_definitions(asio INTERFACE
       ASIO_STANDALONE
       _WIN32_WINNT=0x0601
       NOMINMAX)
   if(WIN32)
       target_link_libraries(asio INTERFACE ws2_32 mswsock)
   endif()
   ```
4. 源码 `#include <asio.hpp>`(standalone 命名空间 `asio::`);消费者 `target_link_libraries(<target> PUBLIC asio)`。

### MinGW g++ 15.1 已知坑清单

- **`-lws2_32 -lmswsock` 必需**:即使只用 `io_context` + `thread_pool`(不联网),asio 的 Windows 层仍引用 Winsock——默认服务调用 `WSAStartup/WSACleanup`(`detail::winsock_init`),IOCP/select 后端引用 winsock 符号。MinGW 不像 MSVC 那样靠 `#pragma comment(lib)` 自动链接,必须显式加 `-lws2_32`(必)+ `-lmswsock`(建议;纯线程池不实例化 socket 类型时未必引用 mswsock 的 ConnectEx/AcceptEx 等符号,但加上无害且始终存在)。**没有任何 `ASIO_NO_*`/`BOOST_ASIO_NO_*` 宏能免除 Windows 下的 winsock 依赖**;`ASIO_NO_SSL` 只免 OpenSSL。
- **`_WIN32_WINNT=0x0601`**:asio `detail/config.hpp` 在未定义时会发 `#warning "Please define _WIN32_WINNT..."` 并按默认值处理(旧版默认 0x0501,较新版默认 0x0601)。显式定义消除不确定性与告警;项目背景已确认本环境用 0x0601。
- **`NOMINMAX` / `WIN32_LEAN_AND_MEAN`**:asio 的 config.hpp 已自动定义(可用 `ASIO_NO_NOMINMAX` / `ASIO_NO_WIN32_LEAN_AND_MEAN` 关闭),通常无需手动;显式定义也无害,可防其他 Windows 头引入 min/max 宏。
- **`ASIO_STANDALONE` / `ASIO_HEADER_ONLY`**:standalone 分发在 C++11+ 编译器上会自动检测并定义 `ASIO_STANDALONE`;`ASIO_HEADER_ONLY` 默认开启(除非定义 `ASIO_SEPARATE_COMPILATION` 或 `ASIO_DYN_LINK`)。头文件包无需额外宏即可 header-only;显式定义只是文档化意图。
- **线程模型**:`asio::thread_pool` 用 `std::thread`。MinGW-w64 g++ 15.1(posix 线程模型发行版)下可直接使用;若链接报 `pthread`/`winpthread` 未定义,加 `-pthread`(或 `-lwinpthread`)。
- **命名空间与宏前缀**:standalone 用 `asio::` 与 `ASIO_*`;Boost 版用 `boost::asio::` 与 `BOOST_ASIO_*`。本项目选 standalone。

### 落地执行记录(2026-08-02,用户确认后执行)

- 用户拍板选 standalone Asio 1.38.2。
- 已下载 GitHub tag 归档(codeload,2.8M)并解压,仅保留头文件到 `third_party/asio-1.38.2/`(include 根,559 个头文件)。
- 顶层 `CMakeLists.txt` 已建 `asio` INTERFACE target:include 指向 `third_party/asio-1.38.2`,定义 `ASIO_STANDALONE`/`_WIN32_WINNT=0x0601`/`NOMINMAX`,WIN32 下链接 `ws2_32 mswsock`。
- 验证:`cmake -S . -B build -G Ninja` 配置成功;冒烟程序(`asio::io_context` + `asio::post` + `io.run()`)编译运行输出 "asio ok"。
- 注:下载时 github.com 首页可达但 codeload 首次连接超时,重试成功——网络有瞬时抖动。
