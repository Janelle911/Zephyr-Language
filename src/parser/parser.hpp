// ============================================================================
// File: src/parser/parser.hpp
// Purpose: Recursive-descent parser with Pratt expression parsing
// ============================================================================
#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "../ast/ast.hpp"
#include "../lexer/token.hpp"
#include "../support/diagnostic.hpp"

namespace zephyr::parser {

/// Parses a Zephyr token stream into a module AST.
class Parser {
public:
    /// Bind the parser to a token stream and a diagnostic sink.
    Parser(const std::vector<lexer::Token>& tokens, FileId file, DiagnosticBag& diagnostics);

    /// Parse the whole module; returns nullopt when recovery cannot continue.
    [[nodiscard]] std::optional<ast::Module> parse_module();

private:
    using Token = lexer::Token;
    using TokenKind = lexer::TokenKind;

    [[nodiscard]] const Token& peek(usize offset = 0U) const;
    [[nodiscard]] bool check(TokenKind kind) const;
    bool match(TokenKind kind);
    Token expect(TokenKind kind, std::string_view message);
    void error(std::string_view message);
    void synchronize();

    [[nodiscard]] ast::Expr make_expr(ast::ExprNode node, Span span);
    [[nodiscard]] ast::Expr parse_expr(i32 min_precedence);
    [[nodiscard]] ast::Expr parse_prefix();
    [[nodiscard]] ast::Expr parse_postfix(ast::Expr expression);
    [[nodiscard]] ast::BlockExpr parse_block();
    [[nodiscard]] ast::Expr parse_if();
    [[nodiscard]] ast::Expr parse_while();
    [[nodiscard]] ast::Expr parse_loop();
    [[nodiscard]] ast::Expr parse_for();
    [[nodiscard]] ast::Expr parse_match();
    [[nodiscard]] ast::Expr parse_closure();
    [[nodiscard]] ast::Pattern parse_pattern();
    [[nodiscard]] ast::Stmt parse_statement();
    [[nodiscard]] std::optional<ast::Item> parse_item();
    [[nodiscard]] ast::FnItem parse_function(bool is_public, bool is_async);
    [[nodiscard]] ast::Param parse_param();
    [[nodiscard]] std::vector<std::string> parse_generics(
        std::unordered_map<std::string, std::string>& bounds);
    [[nodiscard]] std::string parse_type_name();

    const std::vector<Token>& tokens_;
    FileId file_;
    DiagnosticBag& diagnostics_;
    usize position_ = 0;
    ast::ExprId next_id_ = 0;
};

} // namespace zephyr::parser
