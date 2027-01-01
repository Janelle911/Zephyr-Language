// ============================================================================
// File: src/support/diagnostic.hpp
// Purpose: Source spans, diagnostic bag and pretty error rendering
// ============================================================================
#pragma once

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "format.hpp"
#include "types.hpp"

namespace zephyr {

/// Byte range and 1-based start position of a source fragment.
struct Span {
    usize offset = 0; ///< Byte offset of the first character.
    usize length = 0; ///< Length in bytes.
    u32 line = 1;     ///< 1-based line of the first character.
    u32 column = 1;   ///< 1-based column of the first character.

    /// Byte offset just past the fragment.
    [[nodiscard]] constexpr usize end() const noexcept { return offset + length; }
};

/// Identifier of a source file registered in SourceManager.
using FileId = usize;

/// Owns source buffers and renders diagnostics against them.
class SourceManager {
public:
    /// Register a source buffer and return its identifier.
    FileId add(std::string name, std::string source) {
        files_.push_back({std::move(name), std::move(source)});
        return files_.size() - 1U;
    }

    /// Name of a registered file.
    [[nodiscard]] std::string_view name(FileId file) const { return files_[file].name; }

    /// Text of a registered file.
    [[nodiscard]] std::string_view text(FileId file) const { return files_[file].source; }

    /// Convert a byte offset into a 1-based line and column pair.
    [[nodiscard]] std::pair<u32, u32> line_column(FileId file, usize offset) const {
        const std::string_view source = text(file);
        const usize safe = std::min(offset, source.size());
        const usize prefix = static_cast<usize>(
            std::count(source.begin(), source.begin() + static_cast<std::string_view::difference_type>(safe), '\n'));
        const usize line_start = source.rfind('\n', safe == 0U ? 0U : safe - 1U);
        const usize begin = line_start == std::string_view::npos ? 0U : line_start + 1U;
        return {static_cast<u32>(prefix + 1U), static_cast<u32>(safe - begin + 1U)};
    }

    /// Create a span covering [offset, offset + length).
    [[nodiscard]] Span make_span(FileId file, usize offset, usize length) const {
        const auto [line, column] = line_column(file, offset);
        return Span{offset, length, line, column};
    }

private:
    struct File {
        std::string name;
        std::string source;
    };
    std::vector<File> files_;
};

/// Severity of a diagnostic.
enum class Severity : u8 { Error, Warning, Note };

/// A single diagnostic attached to a source span.
struct Diagnostic {
    Severity severity = Severity::Error;
    FileId file = 0;
    Span span;
    std::string message;
};

/// Collects diagnostics and renders them with source snippets.
class DiagnosticBag {
public:
    /// Append a diagnostic.
    void add(Diagnostic diagnostic) { diagnostics_.push_back(std::move(diagnostic)); }

    /// Append an error diagnostic (shortcut).
    void error(FileId file, Span span, std::string message) {
        add({Severity::Error, file, span, std::move(message)});
    }

    /// Append a warning diagnostic (shortcut).
    void warning(FileId file, Span span, std::string message) {
        add({Severity::Warning, file, span, std::move(message)});
    }

    /// True when at least one error was reported.
    [[nodiscard]] bool has_errors() const {
        return std::any_of(diagnostics_.begin(), diagnostics_.end(), [](const Diagnostic& item) {
            return item.severity == Severity::Error;
        });
    }

    /// Number of collected diagnostics.
    [[nodiscard]] usize size() const noexcept { return diagnostics_.size(); }

    /// Render all diagnostics as one string.
    [[nodiscard]] std::string render(const SourceManager& sources) const {
        std::string output;
        for (const Diagnostic& item : diagnostics_) {
            output += render_one(sources, item);
        }
        return output;
    }

    /// Render all diagnostics and print them to stdout.
    void print(const SourceManager& sources) const {
        const std::string output = render(sources);
        if (!output.empty()) {
            std::cout << output;
        }
    }

    /// Remove all diagnostics.
    void clear() noexcept { diagnostics_.clear(); }

private:
    [[nodiscard]] static std::string_view severity_name(Severity severity) {
        switch (severity) {
        case Severity::Error: return "error";
        case Severity::Warning: return "warning";
        case Severity::Note: return "note";
        }
        return "diagnostic";
    }

    [[nodiscard]] static std::string render_one(const SourceManager& sources,
                                                const Diagnostic& item) {
        const std::string_view source = sources.text(item.file);
        const usize line_start = source.rfind('\n', item.span.offset == 0U ? 0U : item.span.offset - 1U);
        const usize begin = line_start == std::string_view::npos ? 0U : line_start + 1U;
        usize end = source.find('\n', item.span.offset);
        if (end == std::string_view::npos) {
            end = source.size();
        }
        const std::string_view line = source.substr(begin, end - begin);
        const usize caret = item.span.column == 0U ? 0U : item.span.column - 1U;
        const usize width = std::max<usize>(1U, std::min<usize>(item.span.length, line.size() - caret));

        return zephyr::format("{}:{}:{}: {}: {}\n| {}\n| {}{}\n", sources.name(item.file),
                      item.span.line, item.span.column, severity_name(item.severity),
                      item.message, line, std::string(caret, ' '), std::string(width, '^'));
    }

    std::vector<Diagnostic> diagnostics_;
};

} // namespace zephyr
