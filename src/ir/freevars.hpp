// ============================================================================
// File: src/ir/freevars.hpp
// Purpose: Free-variable analysis declarations for closure capture
// ============================================================================
#pragma once

#include <string>
#include <unordered_set>

#include "../ast/ast.hpp"

namespace zephyr::ir::detail {

/// Collect identifiers that are not bound by the surrounding scope.
void collect_free(const ast::Expr& expression, std::unordered_set<std::string>& free,
                  std::unordered_set<std::string>& bound);

/// Block overload used by compound expressions.
void collect_free(const ast::BlockExpr& block, std::unordered_set<std::string>& free,
                  std::unordered_set<std::string>& bound);

/// Statement overload used while walking blocks.
void collect_statement_free(const ast::Stmt& statement, std::unordered_set<std::string>& free,
                            std::unordered_set<std::string>& bound);

} // namespace zephyr::ir::detail
