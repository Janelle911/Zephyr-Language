// ============================================================================
// File: src/support/io.hpp
// Purpose: File I/O helpers returning Result instead of sentinels
// ============================================================================
#pragma once

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

#include "result.hpp"

namespace zephyr {

/// Error reported by the file helpers.
struct IoError {
    std::string path;    ///< Path that caused the failure.
    std::string message; ///< Human readable reason.
};

/// Read a whole file in binary mode.
[[nodiscard]] inline Result<std::string, IoError> read_file(std::string_view path) {
    const std::filesystem::path file_path{std::string{path}};
    std::ifstream stream{file_path, std::ios::binary};
    if (!stream.is_open()) {
        return err(IoError{std::string{path}, "cannot open file"});
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

/// Write a whole file in binary mode.
[[nodiscard]] inline Result<void, IoError> write_file(std::string_view path,
                                                      std::string_view content) {
    const std::filesystem::path file_path{std::string{path}};
    std::ofstream stream{file_path, std::ios::binary};
    if (!stream.is_open()) {
        return err(IoError{std::string{path}, "cannot create file"});
    }
    stream.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!stream) {
        return err(IoError{std::string{path}, "write failed"});
    }
    return {};
}

} // namespace zephyr
