// ============================================================================
// File: src/support/assert.hpp
// Purpose: Internal-error assertion without <cassert> or <cstdlib>
// ============================================================================
#pragma once

#include <stdexcept>
#include <string>

namespace zephyr {

/// Exception type used for violated internal invariants.
class InternalError : public std::runtime_error {
public:
    /// Construct with a diagnostic message.
    explicit InternalError(const std::string& message) : std::runtime_error(message) {}
};

} // namespace zephyr

/// Throw InternalError with context when the condition is false.
#define ZEPHYR_ASSERT(condition, message)                                      \
    do {                                                                       \
        if (!(condition)) {                                                    \
            throw zephyr::InternalError(std::string("ZEPHYR_ASSERT: ") +       \
                                        std::string(message));                 \
        }                                                                      \
    } while (false)
