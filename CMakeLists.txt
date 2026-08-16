cmake_minimum_required(VERSION 3.16)
project(thread_pool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- thread_pool: the library itself (header-only, zero third-party deps) ---
# Consumers: target_link_libraries(<target> PUBLIC thread_pool)
#            #include <thread_pool/thread_pool.hpp>
# The standalone-Asio backend was removed per
# docs/adr/0001-pure-std-threadpool-backend.md (pure C++17 standard library).
add_library(thread_pool INTERFACE)
target_include_directories(thread_pool INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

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
