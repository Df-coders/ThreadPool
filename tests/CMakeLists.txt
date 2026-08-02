# Test suite for thread_pool (doctest v2.5.3, single header in third_party/doctest/).
add_executable(thread_pool_tests
    main.cpp
    test_submit.cpp
    test_post.cpp
    test_concurrency.cpp
    test_lifecycle.cpp
)

target_link_libraries(thread_pool_tests PRIVATE thread_pool)

# doctest lives at third_party/doctest/doctest.h -> include root is third_party/
# this dir provides async_utils.hpp
target_include_directories(thread_pool_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../third_party")

add_test(NAME thread_pool_tests COMMAND thread_pool_tests)
