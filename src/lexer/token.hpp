// ============================================================================
// File: src/lexer/token.hpp
// Purpose: Token kinds and token definition for the Zephyr lexer
// ============================================================================
#pragma once

#include <string_view>

#include "../support/diagnostic.hpp"
#include "../support/types.hpp"

namespace zephyr::lexer {

/// All token kinds produced by the lexer.
enum class TokenKind : u8 {
    Eof,
    Identifier,
    Integer,
    Float,
    String,
    Char,
    // keywords
    Fn,
    Let,
    Mut,
    Struct,
    Enum,
    Trait,
    Impl,
    If,
    Else,
    While,
    For,
    In,
    Loop,
    Match,
    Return,
    Break,
    Continue,
    True,
    False,
    As,
    Async,
    Await,
    TypeKw,
    ConstKw,
    ModKw,
    UseKw,
    ImportKw,
    FromKw,
    ClassKw,
    Pub,
    SelfType,
    SelfValue,
    // delimiters
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Comma,
    Semicolon,
    Colon,
    DoubleColon,
    Arrow,
    FatArrow,
    Dot,
    DotDot,
    DotDotEq,
    Question,
    // operators
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Eq,
    EqEq,
    NotEq,
    Lt,
    Gt,
    LtEq,
    GtEq,
    AndAnd,
    OrOr,
    Bang,
    Amp,
    Pipe,
    Shl,
    Shr,
    PlusEq,
    MinusEq,
    StarEq,
    SlashEq,
    // misc
    Underscore,
    Unknown,
};

/// Human readable name of a token kind.
[[nodiscard]] constexpr std::string_view token_name(TokenKind kind) noexcept {
    switch (kind) {
    case TokenKind::Eof: return "end of file";
    case TokenKind::Identifier: return "identifier";
    case TokenKind::Integer: return "integer literal";
    case TokenKind::Float: return "float literal";
    case TokenKind::String: return "string literal";
    case TokenKind::Char: return "char literal";
    case TokenKind::Fn: return "fn";
    case TokenKind::Let: return "let";
    case TokenKind::Mut: return "mut";
    case TokenKind::Struct: return "struct";
    case TokenKind::Enum: return "enum";
    case TokenKind::Trait: return "trait";
    case TokenKind::Impl: return "impl";
    case TokenKind::If: return "if";
    case TokenKind::Else: return "else";
    case TokenKind::While: return "while";
    case TokenKind::For: return "for";
    case TokenKind::In: return "in";
    case TokenKind::Loop: return "loop";
    case TokenKind::Match: return "match";
    case TokenKind::Return: return "return";
    case TokenKind::Break: return "break";
    case TokenKind::Continue: return "continue";
    case TokenKind::True: return "true";
    case TokenKind::False: return "false";
    case TokenKind::As: return "as";
    case TokenKind::Async: return "async";
    case TokenKind::Await: return "await";
    case TokenKind::TypeKw: return "type";
    case TokenKind::ConstKw: return "const";
    case TokenKind::ModKw: return "mod";
    case TokenKind::UseKw: return "use";
    case TokenKind::ImportKw: return "import";
    case TokenKind::FromKw: return "from";
    case TokenKind::ClassKw: return "class";
    case TokenKind::Pub: return "pub";
    case TokenKind::SelfType: return "Self";
    case TokenKind::SelfValue: return "self";
    case TokenKind::LParen: return "(";
    case TokenKind::RParen: return ")";
    case TokenKind::LBrace: return "{";
    case TokenKind::RBrace: return "}";
    case TokenKind::LBracket: return "[";
    case TokenKind::RBracket: return "]";
    case TokenKind::Comma: return ",";
    case TokenKind::Semicolon: return ";";
    case TokenKind::Colon: return ":";
    case TokenKind::DoubleColon: return "::";
    case TokenKind::Arrow: return "->";
    case TokenKind::FatArrow: return "=>";
    case TokenKind::Dot: return ".";
    case TokenKind::DotDot: return "..";
    case TokenKind::DotDotEq: return "..=";
    case TokenKind::Question: return "?";
    case TokenKind::Plus: return "+";
    case TokenKind::Minus: return "-";
    case TokenKind::Star: return "*";
    case TokenKind::Slash: return "/";
    case TokenKind::Percent: return "%";
    case TokenKind::Eq: return "=";
    case TokenKind::EqEq: return "==";
    case TokenKind::NotEq: return "!=";
    case TokenKind::Lt: return "<";
    case TokenKind::Gt: return ">";
    case TokenKind::LtEq: return "<=";
    case TokenKind::GtEq: return ">=";
    case TokenKind::AndAnd: return "&&";
    case TokenKind::OrOr: return "||";
    case TokenKind::Bang: return "!";
    case TokenKind::Amp: return "&";
    case TokenKind::Pipe: return "|";
    case TokenKind::Shl: return "<<";
    case TokenKind::Shr: return ">>";
    case TokenKind::PlusEq: return "+=";
    case TokenKind::MinusEq: return "-=";
    case TokenKind::StarEq: return "*=";
    case TokenKind::SlashEq: return "/=";
    case TokenKind::Underscore: return "_";
    case TokenKind::Unknown: return "unknown token";
    }
    return "unknown token";
}

/// A lexed token; lexeme views the original source buffer.
struct Token {
    TokenKind kind = TokenKind::Eof; ///< Token category.
    std::string_view lexeme;         ///< Exact source text of the token.
    Span span;                       ///< Source location.
};

/// Map a word to its keyword kind; other words map to Identifier.
[[nodiscard]] constexpr TokenKind keyword_kind(std::string_view word) noexcept {
    if (word == "fn") return TokenKind::Fn;
    if (word == "let") return TokenKind::Let;
    if (word == "mut") return TokenKind::Mut;
    if (word == "struct") return TokenKind::Struct;
    if (word == "enum") return TokenKind::Enum;
    if (word == "trait") return TokenKind::Trait;
    if (word == "impl") return TokenKind::Impl;
    if (word == "if") return TokenKind::If;
    if (word == "else") return TokenKind::Else;
    if (word == "while") return TokenKind::While;
    if (word == "for") return TokenKind::For;
    if (word == "in") return TokenKind::In;
    if (word == "loop") return TokenKind::Loop;
    if (word == "match") return TokenKind::Match;
    if (word == "return") return TokenKind::Return;
    if (word == "break") return TokenKind::Break;
    if (word == "continue") return TokenKind::Continue;
    if (word == "true") return TokenKind::True;
    if (word == "false") return TokenKind::False;
    if (word == "as") return TokenKind::As;
    if (word == "async") return TokenKind::Async;
    if (word == "await") return TokenKind::Await;
    if (word == "type") return TokenKind::TypeKw;
    if (word == "const") return TokenKind::ConstKw;
    if (word == "mod") return TokenKind::ModKw;
    if (word == "use") return TokenKind::UseKw;
    if (word == "import") return TokenKind::ImportKw;
    if (word == "from") return TokenKind::FromKw;
    if (word == "class") return TokenKind::ClassKw;
    if (word == "pub") return TokenKind::Pub;
    if (word == "Self") return TokenKind::SelfType;
    if (word == "self") return TokenKind::SelfValue;
    if (word == "_") return TokenKind::Underscore;
    return TokenKind::Identifier;
}

} // namespace zephyr::lexer
