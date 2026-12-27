// SPDX-License-Identifier: MIT
#include "cppgram/task.h"
#include "connection_pool_test.hpp"
#include <iostream>
#include <stdexcept>

using namespace cppgram::async;

Task<int> compute(int value) {
    int doubled = co_await defer([value] { return 2 * value; });
    co_await cancellation_point();
    co_return doubled + 1;
}

int main() {
    static_assert(sizeof(void*) == 8);
#if defined(__aarch64__) || defined(_M_ARM64)
    std::cout << "Native arm64 runtime\n";
#elif defined(__x86_64__) || defined(_M_X64)
    std::cout << "Native x86_64 runtime\n";
#else
    std::cout << "Other 64-bit runtime\n";
#endif
    Runner runner;
    if (spawn(runner, compute(20)).get() != 41)
        throw std::runtime_error("unexpected nested coroutine result");
    std::stop_source cancellation;
    cancellation.request_stop();
    try {
        (void)compute(1).run_inline(cancellation.get_token());
        throw std::runtime_error("cancelled operation ran");
    } catch (const cppgram::errors::CancelledError&) {}
    std::cout << "Coroutine and cancellation checks passed\n";
    pool_checks::run();
}
