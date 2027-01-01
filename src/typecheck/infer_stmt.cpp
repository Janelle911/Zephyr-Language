// ============================================================================
// File: src/typecheck/infer_stmt.cpp
// Purpose: Statement type checking
// ============================================================================

#include "infer.hpp"

#include <string>
#include <utility>

#include "../support/format.hpp"
#include "../support/visitor.hpp"

namespace zephyr::typecheck {

void TypeChecker::check_statement(const ast::Stmt& statement, Env& environment) {
    std::visit(Overloaded{
                   [&](const ast::LetStmt& declaration) {
                       Type value = declaration.initializer.has_value()
                                        ? infer(*declaration.initializer, environment)
                                        : variable_type(unifier_.fresh());
                       if (declaration.type_name.has_value() &&
                           declaration.type_name->starts_with("dyn ")) {
                           value = type_from_name(*declaration.type_name);
                       } else if (declaration.type_name.has_value()) {
                           const Type expected = type_from_name(*declaration.type_name);
                           const auto matched = unifier_.unify(value, expected);
                           if (!matched.has_value()) {
                               report(statement.span, matched.error());
                           }
                           value = expected;
                       }
                       environment.back()[declaration.name] = value;
                   },
                   [&](const ast::ExprStmt& expression) {
                       (void)infer(expression.expression, environment);
                   },
                   [&](const ast::ReturnStmt& return_statement) {
                       const Type value = return_statement.value.has_value()
                                              ? infer(*return_statement.value, environment)
                                              : unit_type();
                       const auto matched = unifier_.unify(value, current_return_);
                       if (!matched.has_value()) {
                           report(statement.span, matched.error());
                       }
                   },
                   [](const ast::BreakStmt&) {},
                   [](const ast::ContinueStmt&) {},
               },
               statement.node);
}


Type TypeChecker::infer_block(const ast::BlockExpr& block, Env& environment) {
    Env local = environment;
    local.push_back({});
    for (const ast::Stmt& statement : block.statements) {
        check_statement(statement, local);
    }
    if (block.tail != nullptr) {
        return infer(*block.tail, local);
    }
    return unit_type();
}


} // namespace zephyr::typecheck
