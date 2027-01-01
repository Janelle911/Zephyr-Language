// ============================================================================
// File: src/ast/pretty.hpp
// Purpose: Debug pretty-printer for Zephyr AST nodes
// ============================================================================
#pragma once

#include <string>

#include "ast.hpp"

namespace zephyr::ast {

/// Render an AST module as readable source-like text.
class PrettyPrinter {
public:
    /// Print a whole module.
    [[nodiscard]] std::string print(const Module& module);

private:
    void item(const Item& item, std::string& output, i32 indent) const;
    void function(const FnItem& function, std::string& output, i32 indent) const;
    void function_body(const FnItem& function, std::string& output, i32 indent) const;
    void block(const BlockExpr& block, std::string& output, i32 indent) const;
    void statement(const Stmt& statement, std::string& output, i32 indent) const;
    void expression(const Expr& expression, std::string& output, i32 indent) const;
    void pattern(const Pattern& pattern, std::string& output) const;

    [[nodiscard]] static std::string pad(i32 indent);
};

} // namespace zephyr::ast
