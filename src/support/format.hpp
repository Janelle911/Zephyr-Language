// ============================================================================
// File: src/support/format.hpp
// Purpose: std::format wrapper with an ostringstream fallback
// ============================================================================
#pragma once

#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#if __has_include(<format>)
#  include <format>
#endif

namespace zephyr::detail {

/// Replace sequential "{}" placeholders by streaming the arguments.
template <class... Args>
[[nodiscard]] std::string format_fallback(std::string_view fmt, Args&&... args) {
    std::ostringstream out;
    std::size_t cursor = 0;

    auto emit = [&](const auto& value) {
        while (cursor < fmt.size() &&
               !(fmt[cursor] == '{' && cursor + 1U < fmt.size() && fmt[cursor + 1U] == '}')) {
            out << fmt[cursor++];
        }
        if (cursor < fmt.size()) {
            cursor += 2U;
        }
        out << value;
    };

    (emit(args), ...);
    out << fmt.substr(cursor);
    return out.str();
}

} // namespace zephyr::detail

namespace zephyr {

/// Format arguments into a string, using std::format when the toolchain has it.
template <class... Args>
[[nodiscard]] std::string format(std::string_view fmt, Args&&... args) {
#if __has_include(<format>) && defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
    return std::vformat(fmt, std::make_format_args(args...));
#else
    return detail::format_fallback(fmt, std::forward<Args>(args)...);
#endif
}

} // namespace zephyr
