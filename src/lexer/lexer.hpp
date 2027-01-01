// ============================================================================
// File: src/lexer/lexer.hpp
// Purpose: Hand-written UTF-8 aware lexer for Zephyr
// ============================================================================
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "../support/diagnostic.hpp"
#include "token.hpp"

namespace zephyr::lexer {

/// Decode a string literal token into its byte content.
[[nodiscard]] std::string unescape(std::string_view literal);

/// Decode a char literal token into one Unicode code point.
[[nodiscard]] u32 unescape_char(std::string_view literal);

/// Hand-written lexer producing a token stream with source spans.
class Lexer {
public:
    /// Bind the lexer to a source file registered in the manager.
    Lexer(const SourceManager& sources, FileId file);

    /// Tokenize the whole source, reporting lexical errors into diagnostics.
    [[nodiscard]] std::vector<Token> tokenize(DiagnosticBag& diagnostics);

private:
    [[nodiscard]] u32 peek_codepoint() const;
    void advance_codepoint();
    [[nodiscard]] static bool is_ident_start(u32 codepoint);
    [[nodiscard]] static bool is_ident_continue(u32 codepoint);
    [[nodiscard]] static bool is_digit(u32 codepoint);

    void skip_trivia(DiagnosticBag& diagnostics);
    [[nodiscard]] Token lex_identifier(usize begin);
    [[nodiscard]] Token lex_number(usize begin);
    [[nodiscard]] Token lex_string(usize begin, DiagnosticBag& diagnostics);
    [[nodiscard]] Token lex_char(usize begin, DiagnosticBag& diagnostics);
    [[nodiscard]] Token lex_operator(usize begin);

    [[nodiscard]] Token make(TokenKind kind, usize begin) const {
        return Token{kind, source_.substr(begin, cursor_ - begin),
                     sources_.make_span(file_, begin, cursor_ - begin)};
    }

    const SourceManager& sources_;
    FileId file_;
    std::string_view source_;
    usize cursor_ = 0;
};

} // namespace zephyr::lexer
