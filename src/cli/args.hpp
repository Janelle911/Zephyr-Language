// ============================================================================
// File: src/cli/args.hpp
// Purpose: Hand-written command line parser (no external library)
// ============================================================================
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "../support/result.hpp"

namespace zephyr::cli {

/// Parsed command line.
struct CliOptions {
    std::string command; ///< build, check, run, ast or ir.
    std::string file;    ///< Path to the .zy source file.
    bool help = false;   ///< True when help was requested.
};

/// Parse argv-like arguments; the first entry is the program name.
[[nodiscard]] Result<CliOptions, std::string> parse_args(
    std::span<const std::string_view> arguments);

/// Usage text printed by `--help`.
[[nodiscard]] std::string_view usage() noexcept;

} // namespace zephyr::cli
