// ============================================================================
// File: tests/parser_test.cpp
// Purpose: Unit tests for parser, Pratt precedence and error recovery
// ============================================================================

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "../src/ast/pretty.hpp"
#include "../src/lexer/lexer.hpp"
#include "../src/parser/parser.hpp"
#include "harness.hpp"

namespace {

using namespace zephyr;
using namespace zephyr::ast;

SourceManager& manager() {
    static SourceManager sources;
    return sources;
}

Module parse(std::string_view source, DiagnosticBag& diagnostics) {
    const FileId file = manager().add("parser_test.zy", std::string{source});
    lexer::Lexer lexer{manager(), file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    return parser.parse_module().value_or(Module{});
}

const FnItem& first_function(const Module& module) {
    return std::get<FnItem>(module.items.front().node);
}

} // namespace

int main() {
    DiagnosticBag diagnostics;

    const Module hello = parse("fn main() { print(\"Hello, Zephyr!\"); }", diagnostics);
    test::check(!diagnostics.has_errors(), "clean parse has no diagnostics");
    test::check(hello.items.size() == 1U, "one parsed item");
    test::check(first_function(hello).name == "main", "function name");

    const Module precedence = parse("fn f() { let x = 1 + 2 * 3; }", diagnostics);
    const auto& initializer = std::get<LetStmt>(first_function(precedence).body.statements[0].node)
                                  .initializer;
    const auto* outer = std::get_if<BinaryExpr>(&initializer->node);
    test::check(outer != nullptr && outer->op == BinaryExpr::Op::Add, "outer operator is add");
    if (outer != nullptr) {
        const auto* inner = std::get_if<BinaryExpr>(&outer->rhs->node);
        test::check(inner != nullptr && inner->op == BinaryExpr::Op::Mul,
                    "multiplication binds tighter");
    }

    const Module assignment = parse("fn f() { x = 1; }", diagnostics);
    const auto& assignment_expr =
        std::get<ExprStmt>(first_function(assignment).body.statements[0].node).expression;
    test::check(std::get_if<BinaryExpr>(&assignment_expr.node) != nullptr,
                "assignment parsed as binary expression");

    const Module tail = parse("fn f() -> i32 { 1 + 2 }", diagnostics);
    test::check(first_function(tail).body.tail != nullptr, "tail expression captured");
    test::check(first_function(tail).body.statements.empty(), "tail removed from statements");

    const Module control = parse("fn f(x: i32) -> i32 { if x > 0 { return x; } else { return 0; } }",
                                 diagnostics);
    test::check(first_function(control).body.tail != nullptr, "if becomes tail expression");
    test::check(std::get_if<IfExpr>(&first_function(control).body.tail->node) != nullptr,
                "if expression parsed");

    const Module loops = parse("fn f() { while true { break; } loop { continue; } }", diagnostics);
    test::check(first_function(loops).body.statements.size() == 1U, "while statement parsed");
    test::check(first_function(loops).body.tail != nullptr, "loop becomes tail expression");
    test::check(std::get_if<LoopExpr>(&first_function(loops).body.tail->node) != nullptr,
                "loop expression parsed");

    const Module matching = parse("fn f(x: i32) -> i32 { match x { 0 => 1, _ => 2, } }", diagnostics);
    test::check(first_function(matching).body.tail != nullptr, "match becomes tail expression");
    const auto& match_expr = *first_function(matching).body.tail;
    const auto* match_node = std::get_if<MatchExpr>(&match_expr.node);
    test::check(match_node != nullptr && match_node->arms.size() == 2U, "match arms parsed");

    const Module closure = parse("fn f() { let g = |a, b| a + b; }", diagnostics);
    const auto& closure_initializer =
        std::get<LetStmt>(first_function(closure).body.statements[0].node).initializer;
    const auto* closure_node = std::get_if<ClosureExpr>(&closure_initializer->node);
    test::check(closure_node != nullptr && closure_node->parameters.size() == 2U,
                "closure parameters parsed");

    const Module async_module =
        parse("async fn f<T>() { let x = g().await; } pub fn h() {}", diagnostics);
    test::check(first_function(async_module).is_async, "async fn recognized");
    test::check(!first_function(async_module).generics.empty(), "generics parsed");
    const auto& awaited =
        std::get<LetStmt>(first_function(async_module).body.statements[0].node).initializer;
    test::check(awaited.has_value() && std::get_if<AwaitExpr>(&awaited->node) != nullptr,
                "await expression parsed");
    test::check(async_module.items[1].span.line == 1U, "item span recorded");

    const Module declarations = parse(
        "struct Point<T> { x: T, y: T } enum Color { Red, Blue(u32) } "
        "trait Draw { fn draw(&self); } impl Point<i32> { fn zero() -> i32 { 0 } }",
        diagnostics);
    test::check(declarations.items.size() == 4U, "all item kinds parsed");
    test::check(std::holds_alternative<StructItem>(declarations.items[0].node),
                "struct item variant");
    test::check(std::holds_alternative<EnumItem>(declarations.items[1].node),
                "enum item variant");
    test::check(std::holds_alternative<TraitItem>(declarations.items[2].node),
                "trait item variant");
    const auto& implementation = std::get<ImplItem>(declarations.items[3].node);
    test::check(implementation.methods.size() == 1U, "impl method parsed");

    const Module extras = parse(
        "fn f() -> i32 { let a = -1; let b = !true; let c = *p; let d = &x; "
        "let arr = [1, 2, 3]; let tup = (1, 2); let empty = (); let path = foo::bar; "
        "let cast = x as i32; let field = p.x; let index = arr[0]; let ch = 'a'; "
        "let fl = 1.5; let eq = 1 == 2; let shift = 1 << 2; x += 1; x -= 1; "
        "x *= 1; x /= 1; 0 }",
        diagnostics);
    test::check(!diagnostics.has_errors(), "extended expression syntax parses cleanly");
    test::check(first_function(extras).body.statements.size() == 19U,
                "extended statements parsed");

    const Module elseif = parse(
        "fn f(x: i32) -> i32 { if x == 1 { 1 } else if x == 2 { 2 } else { 3 } }", diagnostics);
    const auto* nested_if = std::get_if<IfExpr>(&first_function(elseif).body.tail->node);
    test::check(nested_if != nullptr && nested_if->else_branch.has_value(), "else-if chain parsed");

    const Module variant = parse(
        "fn f(x: i32) -> i32 { match x { Some(y) => y, None => 0, } }", diagnostics);
    const auto* variant_match = std::get_if<MatchExpr>(&first_function(variant).body.tail->node);
    test::check(variant_match != nullptr && variant_match->arms.size() == 2U,
                "variant pattern arms parsed");
    test::check(std::holds_alternative<VariantPattern>(variant_match->arms[0].pattern.node),
                "variant pattern variant recorded");

    const Module modern = parse(
        "struct Point { x: i32, y: i32 } enum Color { Red, Blue(i32) } "
        "impl Point { fn get(self: Point) -> i32 { self.x } } "
        "fn f() -> i32 { let p = Point { x: 1, y: 2 }; let c = Color::Blue(3); "
        "let mut s = 0; for i in 0..3 { s += i; if i == 1 { continue; } "
        "if i == 2 { break; } } let g = |x| x + s; if g(1) == 2 { 1 } else { 0 } }",
        diagnostics);
    test::check(!diagnostics.has_errors(), "modern syntax parses cleanly");
    test::check(modern.items.size() == 4U, "all modern items parsed");
    const auto& modern_fn = std::get<FnItem>(modern.items[3].node);
    bool found_for = false;
    bool found_struct = false;
    bool found_variant = false;
    bool found_closure = false;
    for (const Stmt& statement : modern_fn.body.statements) {
        const auto* expression = std::get_if<ExprStmt>(&statement.node);
        if (expression != nullptr && std::holds_alternative<ForExpr>(expression->expression.node)) {
            found_for = true;
        }
        const auto* declaration = std::get_if<LetStmt>(&statement.node);
        if (declaration == nullptr || !declaration->initializer.has_value()) {
            continue;
        }
        found_struct = found_struct ||
                       std::holds_alternative<StructLiteral>(declaration->initializer->node);
        if (const auto* call =
                std::get_if<CallExpr>(&declaration->initializer->node)) {
            found_variant = found_variant ||
                            std::holds_alternative<PathExpr>(call->callee->node);
        }
        found_closure = found_closure ||
                        std::holds_alternative<ClosureExpr>(declaration->initializer->node);
    }
    test::check(found_for && found_struct && found_variant && found_closure,
                "for, struct literal, variant and closure parsed");

    const Module traits = parse(
        "trait Draw { fn draw(&self, x: i32) -> i32; } "
        "struct P { v: i32 } "
        "impl Draw for P { fn draw(self: P, x: i32) -> i32 { x } } fn main() {}",
        diagnostics);
    test::check(!diagnostics.has_errors(), "trait signatures parse cleanly");
    const auto& draw_trait = std::get<TraitItem>(traits.items[0].node);
    test::check(draw_trait.methods.size() == 1U &&
                    draw_trait.methods[0].parameters.size() == 2U,
                "trait method signature parsed");
    const auto& trait_impl = std::get<ImplItem>(traits.items[2].node);
    test::check(trait_impl.trait_name.has_value() && *trait_impl.trait_name == "Draw",
                "impl trait binding parsed");

    const Module oop_extended = parse(
        "trait Draw { type Item; const MAX: i32 = 5; fn area(self) -> i32 { 1 } } "
        "struct Base { pub x: i32 } "
        "class Child extends Base { y: i32 } "
        "impl Draw for Base { type Item = i32; const MAX: i32 = 5; } "
        "fn useit<T: Draw>(value: T) -> i32 { 1 } fn main() {}",
        diagnostics);
    test::check(!diagnostics.has_errors(), "extended OOP syntax parses cleanly");
    const auto& extended_trait = std::get<TraitItem>(oop_extended.items[0].node);
    test::check(extended_trait.associated_type.has_value() &&
                    extended_trait.constants.size() == 1U &&
                    extended_trait.methods.size() == 1U,
                "trait associated type, const and method parsed");
    const auto& child = std::get<StructItem>(oop_extended.items[2].node);
    test::check(child.is_class && child.parent.has_value() && *child.parent == "Base",
                "class inheritance parsed");
    const auto& bounded = std::get<FnItem>(oop_extended.items[4].node);
    test::check(bounded.generic_bounds.find("T") != bounded.generic_bounds.end(),
                "generic trait bound parsed");

    const Module top_level = parse("let value = 1;\nlet sum = a + b;\nfn main() {}", diagnostics);
    test::check(diagnostics.has_errors() && top_level.items.size() == 1U,
                "top-level let recovers and keeps later items");

    DiagnosticBag malformed;
    (void)parse("fn f() { let x = (1, 2; }", malformed);
    (void)parse("fn f() { let a = [1, 2; }", malformed);
    (void)parse("fn f() { let x = 1 + ; }", malformed);
    test::check(malformed.size() >= 3U, "expression error recovery reports problems");

    PrettyPrinter printer;
    test::check(printer.print(hello).find("print(\"Hello, Zephyr!\")") != std::string::npos,
                "pretty print matches source");

    DiagnosticBag broken;
    const Module recovered = parse("fn f( { let x = ; } fn g() {}", broken);
    test::check(broken.has_errors(), "parser reports syntax errors");
    test::check(!recovered.items.empty(), "parser recovers after errors");

    return test::finish("parser_test");
}
