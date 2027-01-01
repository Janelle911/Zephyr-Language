// ============================================================================
// File: src/lexer/lexer.cpp
// Purpose: Lexer implementation (hand-written, no regex)
// ============================================================================

#include "lexer.hpp"

namespace zephyr::lexer {
namespace {

struct Decoded {
    u32 codepoint;
    usize length;
};

[[nodiscard]] Decoded decode_utf8(std::string_view text, usize offset) {
    const auto first = static_cast<u8>(text[offset]);
    if (first < 0x80U) {
        return {static_cast<u32>(first), 1U};
    }
    const auto continuation = [&](usize index) {
        return (static_cast<u8>(text[index]) & 0xC0U) == 0x80U;
    };
    if ((first & 0xE0U) == 0xC0U) {
        if (offset + 1U >= text.size() || !continuation(offset + 1U)) {
            return {0xFFFDU, 1U};
        }
        const auto second = static_cast<u8>(text[offset + 1U]);
        return {((static_cast<u32>(first) & 0x1FU) << 6U) | (static_cast<u32>(second) & 0x3FU), 2U};
    }
    if ((first & 0xF0U) == 0xE0U) {
        if (offset + 2U >= text.size() || !continuation(offset + 1U) ||
            !continuation(offset + 2U)) {
            return {0xFFFDU, 1U};
        }
        const auto second = static_cast<u8>(text[offset + 1U]);
        const auto third = static_cast<u8>(text[offset + 2U]);
        return {((static_cast<u32>(first) & 0x0FU) << 12U) |
                    ((static_cast<u32>(second) & 0x3FU) << 6U) |
                    (static_cast<u32>(third) & 0x3FU),
                3U};
    }
    if ((first & 0xF8U) == 0xF0U) {
        if (offset + 3U >= text.size() || !continuation(offset + 1U) ||
            !continuation(offset + 2U) || !continuation(offset + 3U)) {
            return {0xFFFDU, 1U};
        }
        const auto second = static_cast<u8>(text[offset + 1U]);
        const auto third = static_cast<u8>(text[offset + 2U]);
        const auto fourth = static_cast<u8>(text[offset + 3U]);
        return {((static_cast<u32>(first) & 0x07U) << 18U) |
                    ((static_cast<u32>(second) & 0x3FU) << 12U) |
                    ((static_cast<u32>(third) & 0x3FU) << 6U) |
                    (static_cast<u32>(fourth) & 0x3FU),
                4U};
    }
    return {0xFFFDU, 1U};
}

void append_utf8(std::string& output, u32 codepoint) {
    if (codepoint <= 0x7FU) {
        output += static_cast<char>(codepoint);
    } else if (codepoint <= 0x7FFU) {
        output += static_cast<char>(0xC0U | (codepoint >> 6U));
        output += static_cast<char>(0x80U | (codepoint & 0x3FU));
    } else if (codepoint <= 0xFFFFU) {
        output += static_cast<char>(0xE0U | (codepoint >> 12U));
        output += static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU));
        output += static_cast<char>(0x80U | (codepoint & 0x3FU));
    } else {
        output += static_cast<char>(0xF0U | (codepoint >> 18U));
        output += static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU));
        output += static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU));
        output += static_cast<char>(0x80U | (codepoint & 0x3FU));
    }
}

[[nodiscard]] u32 hex_value(char digit) noexcept {
    if (digit >= '0' && digit <= '9') return static_cast<u32>(digit - '0');
    if (digit >= 'a' && digit <= 'f') return static_cast<u32>(digit - 'a') + 10U;
    if (digit >= 'A' && digit <= 'F') return static_cast<u32>(digit - 'A') + 10U;
    return 0xFFU;
}

[[nodiscard]] bool is_ascii_digit(char value) noexcept { return value >= '0' && value <= '9'; }

[[nodiscard]] bool is_hex_digit(char value) noexcept { return hex_value(value) != 0xFFU; }

} // namespace

std::string unescape(std::string_view literal) {
    std::string result;
    if (literal.size() < 2U) {
        return result;
    }
    usize index = 1;
    const usize last = literal.size() - 1U;
    while (index < last) {
        if (literal[index] != '\\' || index + 1U >= last) {
            result += literal[index++];
            continue;
        }
        const char escape = literal[index + 1U];
        index += 2U;
        switch (escape) {
        case 'n': result += '\n'; break;
        case 't': result += '\t'; break;
        case 'r': result += '\r'; break;
        case '0': result += '\0'; break;
        case '\\': result += '\\'; break;
        case '"': result += '"'; break;
        case '\'': result += '\''; break;
        case 'x': {
            u32 value = 0;
            for (i32 count = 0; count < 2 && index < last && is_hex_digit(literal[index]); ++count) {
                value = value * 16U + hex_value(literal[index++]);
            }
            result += static_cast<char>(value & 0xFFU);
            break;
        }
        case 'u': {
            u32 value = 0;
            for (i32 count = 0; count < 4 && index < last && is_hex_digit(literal[index]); ++count) {
                value = value * 16U + hex_value(literal[index++]);
            }
            append_utf8(result, value);
            break;
        }
        case '\n': break;
        default: result += escape; break;
        }
    }
    return result;
}

u32 unescape_char(std::string_view literal) {
    const std::string decoded = unescape(literal);
    if (decoded.empty()) {
        return 0U;
    }
    return decode_utf8(decoded, 0U).codepoint;
}

Lexer::Lexer(const SourceManager& sources, FileId file)
    : sources_(sources), file_(file), source_(sources.text(file)) {}

u32 Lexer::peek_codepoint() const {
    if (cursor_ >= source_.size()) {
        return 0U;
    }
    return decode_utf8(source_, cursor_).codepoint;
}

void Lexer::advance_codepoint() {
    if (cursor_ < source_.size()) {
        cursor_ += decode_utf8(source_, cursor_).length;
    }
}

bool Lexer::is_ident_start(u32 codepoint) {
    return (codepoint >= 'A' && codepoint <= 'Z') || (codepoint >= 'a' && codepoint <= 'z') ||
           codepoint == '_' || codepoint >= 0x80U;
}

bool Lexer::is_ident_continue(u32 codepoint) {
    return is_ident_start(codepoint) || is_digit(codepoint);
}

bool Lexer::is_digit(u32 codepoint) { return codepoint >= '0' && codepoint <= '9'; }

void Lexer::skip_trivia(DiagnosticBag& diagnostics) {
    while (cursor_ < source_.size()) {
        const char current = source_[cursor_];
        if (current == ' ' || current == '\t' || current == '\r' || current == '\n') {
            ++cursor_;
            continue;
        }
        if (current == '/' && cursor_ + 1U < source_.size() && source_[cursor_ + 1U] == '/') {
            while (cursor_ < source_.size() && source_[cursor_] != '\n') {
                ++cursor_;
            }
            continue;
        }
        if (current == '/' && cursor_ + 1U < source_.size() && source_[cursor_ + 1U] == '*') {
            const usize begin = cursor_;
            cursor_ += 2U;
            u32 depth = 1;
            while (cursor_ < source_.size() && depth > 0U) {
                if (cursor_ + 1U < source_.size() && source_[cursor_] == '/' &&
                    source_[cursor_ + 1U] == '*') {
                    ++depth;
                    cursor_ += 2U;
                } else if (cursor_ + 1U < source_.size() && source_[cursor_] == '*' &&
                           source_[cursor_ + 1U] == '/') {
                    --depth;
                    cursor_ += 2U;
                } else {
                    ++cursor_;
                }
            }
            if (depth > 0U) {
                diagnostics.error(file_, sources_.make_span(file_, begin, cursor_ - begin),
                                  "unterminated block comment");
            }
            continue;
        }
        break;
    }
}

Token Lexer::lex_identifier(usize begin) {
    while (cursor_ < source_.size() && is_ident_continue(peek_codepoint())) {
        advance_codepoint();
    }
    return make(keyword_kind(source_.substr(begin, cursor_ - begin)), begin);
}

Token Lexer::lex_number(usize begin) {
    bool is_float = false;
    if (source_[cursor_] == '0' && cursor_ + 1U < source_.size() &&
        (source_[cursor_ + 1U] == 'x' || source_[cursor_ + 1U] == 'X' ||
         source_[cursor_ + 1U] == 'b' || source_[cursor_ + 1U] == 'B' ||
         source_[cursor_ + 1U] == 'o' || source_[cursor_ + 1U] == 'O')) {
        cursor_ += 2U;
        while (cursor_ < source_.size() && (is_hex_digit(source_[cursor_]) || source_[cursor_] == '_')) {
            ++cursor_;
        }
    } else {
        while (cursor_ < source_.size() && (is_ascii_digit(source_[cursor_]) || source_[cursor_] == '_')) {
            ++cursor_;
        }
        if (cursor_ + 1U < source_.size() && source_[cursor_] == '.' &&
            is_ascii_digit(source_[cursor_ + 1U])) {
            is_float = true;
            ++cursor_;
            while (cursor_ < source_.size() &&
                   (is_ascii_digit(source_[cursor_]) || source_[cursor_] == '_')) {
                ++cursor_;
            }
        }
        if (cursor_ < source_.size() && (source_[cursor_] == 'e' || source_[cursor_] == 'E')) {
            const usize exponent_begin = cursor_;
            ++cursor_;
            if (cursor_ < source_.size() && (source_[cursor_] == '+' || source_[cursor_] == '-')) {
                ++cursor_;
            }
            if (cursor_ < source_.size() && is_ascii_digit(source_[cursor_])) {
                is_float = true;
                while (cursor_ < source_.size() &&
                       (is_ascii_digit(source_[cursor_]) || source_[cursor_] == '_')) {
                    ++cursor_;
                }
            } else {
                cursor_ = exponent_begin;
            }
        }
    }
    return make(is_float ? TokenKind::Float : TokenKind::Integer, begin);
}

Token Lexer::lex_string(usize begin, DiagnosticBag& diagnostics) {
    ++cursor_;
    bool closed = false;
    while (cursor_ < source_.size()) {
        const char current = source_[cursor_];
        if (current == '"') {
            ++cursor_;
            closed = true;
            break;
        }
        if (current == '\\') {
            ++cursor_;
            if (cursor_ < source_.size()) {
                ++cursor_;
            }
            continue;
        }
        if (current == '\n') {
            break;
        }
        advance_codepoint();
    }
    if (!closed) {
        diagnostics.error(file_, sources_.make_span(file_, begin, cursor_ - begin),
                          "unterminated string literal");
    }
    return make(TokenKind::String, begin);
}

Token Lexer::lex_char(usize begin, DiagnosticBag& diagnostics) {
    ++cursor_;
    bool closed = false;
    while (cursor_ < source_.size()) {
        const char current = source_[cursor_];
        if (current == '\'') {
            ++cursor_;
            closed = true;
            break;
        }
        if (current == '\\') {
            ++cursor_;
            if (cursor_ < source_.size()) {
                ++cursor_;
            }
            continue;
        }
        if (current == '\n') {
            break;
        }
        advance_codepoint();
    }
    if (!closed) {
        diagnostics.error(file_, sources_.make_span(file_, begin, cursor_ - begin),
                          "unterminated character literal");
    }
    return make(TokenKind::Char, begin);
}

Token Lexer::lex_operator(usize begin) {
    const char current = source_[cursor_++];
    const char next = cursor_ < source_.size() ? source_[cursor_] : '\0';
    switch (current) {
    case '(': return make(TokenKind::LParen, begin);
    case ')': return make(TokenKind::RParen, begin);
    case '{': return make(TokenKind::LBrace, begin);
    case '}': return make(TokenKind::RBrace, begin);
    case '[': return make(TokenKind::LBracket, begin);
    case ']': return make(TokenKind::RBracket, begin);
    case ',': return make(TokenKind::Comma, begin);
    case ';': return make(TokenKind::Semicolon, begin);
    case '.':
        if (next == '.') {
            ++cursor_;
            if (cursor_ < source_.size() && source_[cursor_] == '=') {
                ++cursor_;
                return make(TokenKind::DotDotEq, begin);
            }
            return make(TokenKind::DotDot, begin);
        }
        return make(TokenKind::Dot, begin);
    case '?': return make(TokenKind::Question, begin);
    case ':':
        if (next == ':') { ++cursor_; return make(TokenKind::DoubleColon, begin); }
        return make(TokenKind::Colon, begin);
    case '-':
        if (next == '>') { ++cursor_; return make(TokenKind::Arrow, begin); }
        if (next == '=') { ++cursor_; return make(TokenKind::MinusEq, begin); }
        return make(TokenKind::Minus, begin);
    case '+':
        if (next == '=') { ++cursor_; return make(TokenKind::PlusEq, begin); }
        return make(TokenKind::Plus, begin);
    case '*':
        if (next == '=') { ++cursor_; return make(TokenKind::StarEq, begin); }
        return make(TokenKind::Star, begin);
    case '/':
        if (next == '=') { ++cursor_; return make(TokenKind::SlashEq, begin); }
        return make(TokenKind::Slash, begin);
    case '%': return make(TokenKind::Percent, begin);
    case '=':
        if (next == '=') { ++cursor_; return make(TokenKind::EqEq, begin); }
        if (next == '>') { ++cursor_; return make(TokenKind::FatArrow, begin); }
        return make(TokenKind::Eq, begin);
    case '!':
        if (next == '=') { ++cursor_; return make(TokenKind::NotEq, begin); }
        return make(TokenKind::Bang, begin);
    case '<':
        if (next == '=') { ++cursor_; return make(TokenKind::LtEq, begin); }
        if (next == '<') { ++cursor_; return make(TokenKind::Shl, begin); }
        return make(TokenKind::Lt, begin);
    case '>':
        if (next == '=') { ++cursor_; return make(TokenKind::GtEq, begin); }
        if (next == '>') { ++cursor_; return make(TokenKind::Shr, begin); }
        return make(TokenKind::Gt, begin);
    case '&':
        if (next == '&') { ++cursor_; return make(TokenKind::AndAnd, begin); }
        return make(TokenKind::Amp, begin);
    case '|':
        if (next == '|') { ++cursor_; return make(TokenKind::OrOr, begin); }
        return make(TokenKind::Pipe, begin);
    default: return make(TokenKind::Unknown, begin);
    }
}

std::vector<Token> Lexer::tokenize(DiagnosticBag& diagnostics) {
    std::vector<Token> tokens;
    while (true) {
        skip_trivia(diagnostics);
        if (cursor_ >= source_.size()) {
            tokens.push_back(Token{TokenKind::Eof, {}, sources_.make_span(file_, cursor_, 0U)});
            break;
        }
        const usize begin = cursor_;
        const u32 codepoint = peek_codepoint();
        Token token;
        if (is_ident_start(codepoint)) {
            token = lex_identifier(begin);
        } else if (is_digit(codepoint)) {
            token = lex_number(begin);
        } else if (source_[cursor_] == '"') {
            token = lex_string(begin, diagnostics);
        } else if (source_[cursor_] == '\'') {
            token = lex_char(begin, diagnostics);
        } else {
            token = lex_operator(begin);
        }
        if (token.kind == TokenKind::Unknown) {
            diagnostics.error(file_, token.span,
                              zephyr::format("unknown character '{}'", token.lexeme));
        }
        tokens.push_back(std::move(token));
    }
    return tokens;
}

} // namespace zephyr::lexer
