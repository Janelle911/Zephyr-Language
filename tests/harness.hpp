// ============================================================================
// File: tests/harness.hpp
// Purpose: Tiny dependency-free test harness
// ============================================================================
#pragma once

#include <iostream>
#include <string_view>

namespace zephyr::test {

inline int failures = 0;
inline int checks = 0;

/// Check a condition and record a failure with a label.
inline void check(bool condition, std::string_view name) {
    ++checks;
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << name << '\n' << std::flush;
    }
}

/// Print the suite summary and return the process exit code.
inline int finish(std::string_view suite) {
    std::cout << suite << ": " << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}

} // namespace zephyr::test
