cmake_minimum_required(VERSION 3.16)
project(thread_pool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- asio: standalone, header-only dependency (vendored) ---
# Layout: third_party/asio-1.38.2/asio.hpp, so the include dir is the dir itself.
add_library(asio INTERFACE)
target_include_directories(asio INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio-1.38.2")
target_compile_definitions(asio INTERFACE
    ASIO_STANDALONE
    # REQUIRED on MinGW g++ (winpthreads): asio's thread-local small-block
    # recycling allocator (detail/thread_info_base.hpp) corrupts its cache under
    # cross-thread post/run — intermittent segfault at thread_info_base.hpp:153,
    # reproducible with >=2 worker threads + per-iteration io_context. Verified
    # on MinGW g++ 15.1 + asio 1.38.2; disabling the cache fixes it (8/8 stable).
    # Whether this is MinGW-specific is tracked in issue 08-recycling-allocator-verify.
    ASIO_DISABLE_SMALL_BLOCK_RECYCLING
    _WIN32_WINNT=0x0601
    NOMINMAX)
if(WIN32)
    target_link_libraries(asio INTERFACE ws2_32 mswsock)
endif()

# --- thread_pool: the library itself (header-only) ---
# Consumers: target_link_libraries(<target> PUBLIC thread_pool)
#            #include <thread_pool/thread_pool.hpp>
add_library(thread_pool INTERFACE)
target_include_directories(thread_pool INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(thread_pool INTERFACE asio)

if(MINGW)
    # MinGW-w64: statically link the toolchain runtime (libgcc/libstdc++/
    # libwinpthread) into every executable. This system's PATH lists an older
    # Git-bundled MinGW runtime (D:\Tools\Git\mingw64\bin) before the real
    # toolchain, so dynamic runtime DLLs get shadowed and lack entry points
    # (e.g. thread_local -> _register_thread_local_exe_atexit_callback) ->
    # STATUS_ENTRYPOINT_NOT_FOUND at load. Static-linking makes the exes immune
    # to runtime-DLL shadowing. Header-only targets are unaffected.
    add_link_options(-static)
endif()

# --- tests (doctest + CTest) ---
enable_testing()
add_subdirectory(tests)

# --- consumer example ---
add_subdirectory(examples)
