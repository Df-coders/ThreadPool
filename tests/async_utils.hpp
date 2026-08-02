// Async assertion helpers for the thread_pool test suite.
// MinGW has no TSan, so concurrency correctness is verified by behavior:
// poll until a predicate holds or the timeout elapses.
#pragma once

#include <chrono>
#include <thread>

namespace tp_test {

// Poll pred() until it returns true or timeout elapses. Returns true if pred
// became true within the timeout (best-effort: returns pred() once more on
// timeout so a false-negative only happens if it's still false then).
template <typename Pred>
bool wait_until(Pred pred, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred())
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return pred();
}

} // namespace tp_test
