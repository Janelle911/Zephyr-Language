// ============================================================================
// File: src/ir/freevars.cpp
// Purpose: Free-variable analysis for closure capture
// ============================================================================

#include "freevars.hpp"

#include <unordered_set>

#include "../support/visitor.hpp"

namespace zephyr::ir::detail {

void collect_free(const ast::Expr& expression, std::unordered_set<std::string>& free,
                  std::unordered_set<std::string>& bound);
void collect_statement_free(const ast::Stmt& statement, std::unordered_set<std::string>& free,
                            std::unordered_set<std::string>& bound);

void collect_free(const ast::BlockExpr& block, std::unordered_set<std::string>& free,
                  std::unordered_set<std::string>& bound) {
    for (const ast::Stmt& statement : block.statements) {
        collect_statement_free(statement, free, bound);
    }
    if (block.tail != nullptr) {
        collect_free(*block.tail, free, bound);
    }
}

void collect_statement_free(const ast::Stmt& statement, std::unordered_set<std::string>& free,
                            std::unordered_set<std::string>& bound) {
    std::visit(Overloaded{
                   [&](const ast::LetStmt& declaration) {
                       collect_free(*declaration.initializer, free, bound);
                       bound.insert(declaration.name);
                   },
                   [&](const ast::ExprStmt& value) { collect_free(value.expression, free, bound); },
                   [&](const ast::ReturnStmt& value) {
                       if (value.value.has_value()) {
                           collect_free(*value.value, free, bound);
                       }
                   },
                   [&](const ast::BreakStmt&) {},
                   [&](const ast::ContinueStmt&) {},
               },
               statement.node);
}

void collect_free(const ast::Expr& expression, std::unordered_set<std::string>& free,
                  std::unordered_set<std::string>& bound) {
    std::visit(Overloaded{
                   [&](const ast::Identifier& value) {
                       if (bound.find(value.name) == bound.end()) {
                           free.insert(value.name);
                       }
                   },
                   [&](const ast::BinaryExpr& value) {
                       collect_free(*value.lhs, free, bound);
                       collect_free(*value.rhs, free, bound);
                   },
                   [&](const ast::UnaryExpr& value) { collect_free(*value.operand, free, bound); },
                   [&](const ast::CallExpr& value) {
                       collect_free(*value.callee, free, bound);
                       for (const ast::Expr& argument : value.arguments) {
                           collect_free(argument, free, bound);
                       }
                   },
                   [&](const ast::FieldExpr& value) { collect_free(*value.object, free, bound); },
                   [&](const ast::IndexExpr& value) {
                       collect_free(*value.object, free, bound);
                       collect_free(*value.index, free, bound);
                   },
                   [&](const ast::BlockExpr& value) {
                       for (const ast::Stmt& statement : value.statements) {
                           collect_statement_free(statement, free, bound);
                       }
                       if (value.tail != nullptr) {
                           collect_free(*value.tail, free, bound);
                       }
                   },
                   [&](const ast::IfExpr& value) {
                       collect_free(*value.condition, free, bound);
                       collect_free(value.then_branch, free, bound);
                       if (value.else_branch.has_value()) {
                           collect_free(*value.else_branch, free, bound);
                       }
                   },
                   [&](const ast::WhileExpr& value) {
                       collect_free(*value.condition, free, bound);
                       collect_free(value.body, free, bound);
                   },
                   [&](const ast::LoopExpr& value) { collect_free(value.body, free, bound); },
                   [&](const ast::ForExpr& value) {
                       collect_free(*value.range, free, bound);
                       bound.insert(value.name);
                       collect_free(value.body, free, bound);
                   },
                   [&](const ast::RangeExpr& value) {
                       collect_free(*value.start, free, bound);
                       collect_free(*value.end, free, bound);
                   },
                   [&](const ast::MatchExpr& value) {
                       collect_free(*value.scrutinee, free, bound);
                       for (const ast::MatchArm& arm : value.arms) {
                           if (const auto* variant =
                                   std::get_if<ast::VariantPattern>(&arm.pattern.node)) {
                               for (const std::string& name : variant->bindings) {
                                   bound.insert(name);
                               }
                           } else if (const auto* binding =
                                          std::get_if<ast::BindingPattern>(&arm.pattern.node)) {
                               bound.insert(binding->name);
                           }
                           if (arm.guard.has_value()) {
                               collect_free(*arm.guard, free, bound);
                           }
                           collect_free(arm.body, free, bound);
                       }
                   },
                   [&](const ast::ClosureExpr& value) {
                       for (const std::string& parameter : value.parameters) {
                           bound.insert(parameter);
                       }
                       collect_free(*value.body, free, bound);
                   },
                   [&](const ast::AwaitExpr& value) { collect_free(*value.operand, free, bound); },
                   [&](const ast::CastExpr& value) { collect_free(*value.operand, free, bound); },
                   [&](const ast::ArrayExpr& value) {
                       for (const ast::Expr& item : value.elements) {
                           collect_free(item, free, bound);
                       }
                   },
                   [&](const ast::TupleExpr& value) {
                       for (const ast::Expr& item : value.elements) {
                           collect_free(item, free, bound);
                       }
                   },
                   [&](const ast::StructLiteral& value) {
                       for (const auto& [name, item] : value.fields) {
                           (void)name;
                           collect_free(item, free, bound);
                       }
                   },
                   [&](const ast::VariantExpr& value) {
                       for (const ast::Expr& item : value.arguments) {
                           collect_free(item, free, bound);
                       }
                   },
                   [](const auto&) {},
               },
               expression.node);
}


} // namespace zephyr::ir::detail
