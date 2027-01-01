// ============================================================================
// File: tests/ast_test.cpp
// Purpose: Unit tests for AST construction and pretty printing
// ============================================================================

#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "../src/ast/pretty.hpp"
#include "../src/support/visitor.hpp"
#include "harness.hpp"

namespace {

using namespace zephyr;
using namespace zephyr::ast;

Expr make_binary(ExprId id, BinaryExpr::Op op, Expr lhs, Expr rhs, Span span) {
    return Expr{id,
                BinaryExpr{op, std::make_unique<Expr>(std::move(lhs)),
                           std::make_unique<Expr>(std::move(rhs))},
                span};
}

} // namespace

int main() {
    const Span span{0U, 1U, 1U, 1U};

    auto sum = make_binary(3U, BinaryExpr::Op::Add,
                           Expr{1U, IntLiteral{1U}, span},
                           Expr{2U, IntLiteral{2U}, span}, span);

    std::vector<Stmt> statements;
    statements.push_back(Stmt{LetStmt{"x", false, std::nullopt, std::move(sum)}, span});

    std::vector<Expr> arguments;
    arguments.push_back(Expr{6U, StringLiteral{"hi"}, span});
    Expr call{4U,
              CallExpr{std::make_unique<Expr>(Expr{5U, Identifier{"print"}, span}),
                       std::move(arguments)},
              span};
    statements.push_back(Stmt{ExprStmt{std::move(call), true}, span});

    FnItem function;
    function.name = "main";
    function.body = BlockExpr{std::move(statements), nullptr};

    Module module;
    module.items.push_back(Item{std::move(function), span});
    module.span = span;

    PrettyPrinter printer;
    const std::string text = printer.print(module);

    test::check(text.find("fn main()") != std::string::npos, "pretty prints function");
    test::check(text.find("let x = 1 + 2;") != std::string::npos, "pretty prints binary expr");
    test::check(text.find("print(\"hi\");") != std::string::npos, "pretty prints call");

    const auto& main_function = std::get<FnItem>(module.items[0].node);
    bool found_identifier = false;
    const auto& print_statement = std::get<ExprStmt>(main_function.body.statements[1].node);
    const auto& call_node = std::get<CallExpr>(print_statement.expression.node);
    std::visit(Overloaded{
                   [&](const Identifier& value) { found_identifier = value.name == "print"; },
                   [](const auto&) {},
               },
               call_node.callee->node);
    test::check(found_identifier, "std::visit finds identifier node");

    test::check(std::holds_alternative<ExprStmt>(main_function.body.statements[1].node),
                "statement variant keeps ExprStmt");
    test::check(std::get<ExprStmt>(main_function.body.statements[1].node).has_semicolon,
                "semicolon flag preserved");
    test::check(module.items[0].span.line == 1U && module.items[0].span.column == 1U,
                "span preserved on item");

    return test::finish("ast_test");
}
