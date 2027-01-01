// ============================================================================
// File: tests/lexer_test.cpp
// Purpose: Unit tests for the Zephyr lexer
// ============================================================================

#include <string>
#include <string_view>
#include <vector>

#include "../src/lexer/lexer.hpp"
#include "harness.hpp"

namespace {

using zephyr::DiagnosticBag;
using zephyr::SourceManager;
using zephyr::lexer::Lexer;
using zephyr::lexer::Token;
using zephyr::lexer::TokenKind;
using zephyr::lexer::unescape;
using zephyr::lexer::unescape_char;

SourceManager& manager() {
    static SourceManager sources;
    return sources;
}

std::vector<Token> lex(std::string_view source, DiagnosticBag& diagnostics) {
    const auto file = manager().add("test.zy", std::string{source});
    Lexer lexer{manager(), file};
    return lexer.tokenize(diagnostics);
}

void expect_kinds(const std::vector<Token>& tokens,
                  const std::vector<TokenKind>& kinds, std::string_view name) {
    bool matched = tokens.size() == kinds.size() + 1U;
    if (matched) {
        for (zephyr::usize index = 0; index < kinds.size(); ++index) {
            if (tokens[index].kind != kinds[index]) {
                matched = false;
                break;
            }
        }
    }
    matched = matched && tokens.back().kind == TokenKind::Eof;
    zephyr::test::check(matched, name);
}

} // namespace

int main() {
    DiagnosticBag diagnostics;

    const auto keywords = lex("fn let mut struct enum trait impl if else while for in loop "
                              "match return break continue true false as async await pub Self self _",
                              diagnostics);
    expect_kinds(keywords,
                 {TokenKind::Fn, TokenKind::Let, TokenKind::Mut, TokenKind::Struct,
                  TokenKind::Enum, TokenKind::Trait, TokenKind::Impl, TokenKind::If,
                  TokenKind::Else, TokenKind::While, TokenKind::For, TokenKind::In,
                  TokenKind::Loop, TokenKind::Match, TokenKind::Return, TokenKind::Break,
                  TokenKind::Continue, TokenKind::True, TokenKind::False, TokenKind::As,
                  TokenKind::Async, TokenKind::Await, TokenKind::Pub, TokenKind::SelfType,
                  TokenKind::SelfValue, TokenKind::Underscore},
                 "keyword recognition");

    const auto identifiers = lex("foo bar_baz \xC3\xA9t\xC3\xA9 alpha123", diagnostics);
    expect_kinds(identifiers,
                 {TokenKind::Identifier, TokenKind::Identifier, TokenKind::Identifier,
                  TokenKind::Identifier},
                 "ASCII and Unicode identifiers");
    zephyr::test::check(identifiers[2].lexeme == "\xC3\xA9t\xC3\xA9", "UTF-8 identifier lexeme");

    const auto numbers = lex("0 42 1_000 0xFF 0b1010 0o77 3.14 1e5 2.5E-2", diagnostics);
    expect_kinds(numbers,
                 {TokenKind::Integer, TokenKind::Integer, TokenKind::Integer, TokenKind::Integer,
                  TokenKind::Integer, TokenKind::Integer, TokenKind::Float, TokenKind::Float,
                  TokenKind::Float},
                 "numeric literals");

    const std::string literal = "\"a\\n\\u0042\\x43\"";
    zephyr::test::check(unescape(literal) == "a\nBC", "string escapes");
    const std::string character = "'" + std::string("\xC3\xA9") + "'";
    zephyr::test::check(unescape_char(character) == 0xE9U, "Unicode char literal");

    const auto ranges = lex("0..5 0..=5", diagnostics);
    expect_kinds(ranges,
                 {TokenKind::Integer, TokenKind::DotDot, TokenKind::Integer,
                  TokenKind::Integer, TokenKind::DotDotEq, TokenKind::Integer},
                 "range operators");

    const auto strings = lex("\"hello\" 'x' \"escaped \\\" quote\"", diagnostics);
    expect_kinds(strings, {TokenKind::String, TokenKind::Char, TokenKind::String},
                 "string and char tokens");

    const auto comments = lex("// line\n/* outer /* inner */ still */ fn", diagnostics);
    expect_kinds(comments, {TokenKind::Fn}, "nested comments");

    const auto operators = lex("-> => :: == != <= >= && || << >> += -= *= /= + - * / % = ! & | < > : . ? ( ) { } [ ] , ;",
                               diagnostics);
    zephyr::test::check(operators.size() == 38U, "operator token count");
    zephyr::test::check(operators[0].kind == TokenKind::Arrow &&
                            operators[1].kind == TokenKind::FatArrow &&
                            operators[2].kind == TokenKind::DoubleColon,
                        "multi-character operators");

    SourceManager sources;
    const auto file = sources.add("spans.zy", "fn main() {\n  let x = 1;\n}\n");
    const auto spanned = [&] {
        Lexer lexer{sources, file};
        return lexer.tokenize(diagnostics);
    }();
    bool span_ok = false;
    for (const Token& token : spanned) {
        if (token.lexeme == "let") {
            span_ok = token.span.line == 2U && token.span.column == 3U;
        }
    }
    zephyr::test::check(span_ok, "source line and column");

    DiagnosticBag broken;
    const auto unterminated = lex("\"never closed", broken);
    zephyr::test::check(broken.has_errors(), "unterminated string reported");
    zephyr::test::check(!unterminated.empty(), "lexer still produces EOF after error");

    DiagnosticBag bad_comment;
    (void)lex("/* not closed", bad_comment);
    zephyr::test::check(bad_comment.has_errors(), "unterminated comment reported");

    DiagnosticBag bad_char;
    (void)lex("@", bad_char);
    zephyr::test::check(bad_char.has_errors(), "unknown character reported");

    bool all_named = true;
    for (zephyr::u32 index = 0; index <= static_cast<zephyr::u32>(TokenKind::Unknown); ++index) {
        const TokenKind kind = static_cast<TokenKind>(static_cast<zephyr::u8>(index));
        all_named = all_named && !token_name(kind).empty();
    }
    zephyr::test::check(all_named, "every token kind has a printable name");

    const std::string escapes = "\"\\n\\t\\r\\0\\\\\\\"\\x41\\u0042\"";
    zephyr::test::check(unescape(escapes) == std::string("\n\t\r\0\\\"AB", 8U),
                        "all string escape kinds decoded");
    const std::string character_escape = "'\\n'";
    zephyr::test::check(unescape_char(character_escape) == '\n', "char escape decoded");
    zephyr::test::check(unescape_char("''") == 0U, "empty char literal handled");

    DiagnosticBag malformed;
    (void)lex("\"line\nbreak\"", malformed);
    (void)lex("'ab", malformed);
    (void)lex("1e+ foo", malformed);
    (void)lex("\"bad\\q\"", malformed);
    zephyr::test::check(malformed.has_errors(), "malformed literals reported");

    const auto invalid_utf8 = lex("\xC3(S", malformed);
    zephyr::test::check(!invalid_utf8.empty(), "invalid UTF-8 still advances");

    const auto separated = lex("0x_F 0b1_0 0o7_7 1_2.3_4e+1_0", diagnostics);
    zephyr::test::check(separated.size() == 5U, "separated digits in all radices");

    return zephyr::test::finish("lexer_test");
}
