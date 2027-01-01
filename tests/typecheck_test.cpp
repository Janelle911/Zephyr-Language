// ============================================================================
// File: tests/typecheck_test.cpp
// Purpose: Unit tests for unification and type inference
// ============================================================================

#include <string>
#include <string_view>

#include "../src/lexer/lexer.hpp"
#include "../src/parser/parser.hpp"
#include "../src/typecheck/infer.hpp"
#include "harness.hpp"

namespace {

using namespace zephyr;
using namespace zephyr::typecheck;

SourceManager& manager() {
    static SourceManager sources;
    return sources;
}

struct CheckResult {
    TypedProgram program;
    std::string diagnostics;
    bool lexical_errors = false;
};

CheckResult check(std::string_view source) {
    const FileId file = manager().add("typecheck_test.zy", std::string{source});
    DiagnosticBag diagnostics;
    lexer::Lexer lexer{manager(), file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    const ast::Module module = parser.parse_module().value_or(ast::Module{});
    TypeChecker checker{manager(), file, diagnostics};
    TypedProgram program = checker.check(module);
    return CheckResult{std::move(program), diagnostics.render(manager()),
                       diagnostics.has_errors()};
}

} // namespace

int main() {
    Unifier unifier;
    const usize variable = unifier.fresh();
    test::check(unifier.unify(variable_type(variable), i32_type()).has_value(),
                "unify variable with concrete type");
    test::check(unifier.unify(i32_type(), f64_type()).has_value() == false,
                "reject incompatible primitives");
    const usize recursive = unifier.fresh();
    const auto infinite = unifier.unify(variable_type(recursive),
                                        function_type({variable_type(recursive), unit_type()}));
    test::check(!infinite.has_value(), "occurs check rejects infinite type");

    const auto simple = check("fn main() { let x = 1 + 2; print(\"hi\"); }");
    test::check(!simple.lexical_errors, "simple program type checks");
    test::check(simple.program.error_count == 0U, "no type errors in simple program");
    test::check(simple.program.expressions.size() >= 5U, "expression types recorded");

    const auto mismatch = check("fn f() -> i32 { let x: i32 = 1.0; x }");
    test::check(mismatch.lexical_errors, "annotation mismatch reported");
    test::check(mismatch.diagnostics.find("type mismatch") != std::string::npos,
                "mismatch message present");

    const auto suggestion = check("fn f() { let value = 1; valu }");
    test::check(suggestion.diagnostics.find("did you mean 'value'") != std::string::npos,
                "suggestion engine hints at similar identifier");

    const auto argument_error = check("fn f(x: i32) {} fn g() { f(1.0); }");
    test::check(argument_error.lexical_errors, "wrong argument type reported");
    test::check(argument_error.diagnostics.find("type mismatch") != std::string::npos,
                "argument mismatch message present");

    const auto condition_error = check("fn f() { if 1 { } }");
    test::check(condition_error.lexical_errors, "non-bool condition reported");

    const auto return_error = check("fn f() -> i32 { return true; }");
    test::check(return_error.lexical_errors, "return type mismatch reported");

    const auto generic = check("fn id<T>(x: T) -> T { x } fn f() -> i32 { id(1) }");
    test::check(!generic.lexical_errors, "generic function instantiates cleanly");

    const auto closure = check("fn f() { let add = |a| a + 1; }");
    test::check(!closure.lexical_errors, "closure inference clean");

    const auto arithmetic = check("fn f() -> f64 { 1.5 + 2.5 }");
    test::check(!arithmetic.lexical_errors, "floating arithmetic compatible");

    test::check(same_type(i32_type(), i32_type()), "same_type accepts equal primitives");
    test::check(!same_type(i32_type(), f64_type()), "same_type rejects different primitives");
    test::check(!same_type(variable_type(1U), variable_type(2U)),
                "same_type distinguishes variables");
    test::check(same_type(function_type({i32_type(), bool_type()}),
                          function_type({i32_type(), bool_type()})),
                "same_type compares function signatures");
    test::check(!same_type(array_type(i32_type()), array_type(f64_type())),
                "same_type compares element types");
    test::check(!same_type(tuple_type({i32_type()}), tuple_type({i32_type(), i32_type()})),
                "same_type compares tuple arity");
    test::check(!same_type(named_type("A"), named_type("B")), "same_type compares named names");
    test::check(type_name(i32_type()) == "i32" && type_name(i64_type()) == "i64",
                "type_name renders integers");
    test::check(type_name(f64_type()) == "f64" && type_name(bool_type()) == "bool",
                "type_name renders float and bool");
    test::check(type_name(string_type()) == "string" && type_name(char_type()) == "char",
                "type_name renders string and char");
    test::check(type_name(unit_type()) == "unit" && type_name(error_type()) == "<error>",
                "type_name renders unit and error");
    test::check(type_name(variable_type(7U)) == "T7", "type_name renders variables");
    test::check(type_name(array_type(i32_type())) == "[i32]", "type_name renders arrays");
    test::check(type_name(tuple_type({i32_type(), bool_type()})) == "(i32, bool)",
                "type_name renders tuples");
    test::check(type_name(function_type({i32_type(), i32_type()})) == "fn(i32) -> i32",
                "type_name renders functions");
    test::check(type_name(named_type("Vec", {i32_type()})) == "Vec<i32>",
                "type_name renders named generics");

    const auto extended = check(
        "fn f() -> i32 { let a = -1; let b = !true; let c = 1 as i32; "
        "let arr = [1, 2, 3]; let tup = (1, true); let n = len(\"hi\"); "
        "let sh = 1 << 2; let eq = 1 == 2; let logic = true && false; a }");
    test::check(!extended.lexical_errors, "extended expressions infer cleanly");

    const auto references = check("fn f() { let r = &1; }");
    test::check(!references.lexical_errors, "reference expression infers cleanly");

    const auto fields = check("fn f() { let p = 1; let a = p.x; let b = a[0]; }");
    test::check(!fields.lexical_errors, "field and index expressions infer cleanly");

    const auto bare_return = check("fn f() { return; }");
    test::check(!bare_return.lexical_errors, "bare return matches unit");

    const auto bad_array = check("fn f() { let a = [1, 1.0]; }");
    test::check(bad_array.lexical_errors, "mixed array elements reported");

    const auto modern = check(
        "struct Point { pub x: i32, pub y: i32 } enum Color { Red, Blue(i32) } "
        "impl Point { fn get(self: Point) -> i32 { self.x } } "
        "fn f() -> i32 { let p = Point { x: 1, y: 2 }; let x = p.x; "
        "let c = Color::Blue(3); let g = |a| a + x; g(2) }");
    test::check(!modern.lexical_errors, "struct, enum, impl and closure infer cleanly");

    const auto for_loop = check("fn f() { let mut s = 0; for i in 0..3 { s += i; } }");
    test::check(!for_loop.lexical_errors, "for loop type checks");

    const auto bad_field = check("struct P { x: i32 } fn f() { let p = P { x: 1 }; p.y }");
    test::check(bad_field.lexical_errors, "unknown struct field reported");

    const auto bad_method = check("struct P { pub x: i32 } fn f() { let p = P { x: 1 }; p.nope() }");
    test::check(bad_method.lexical_errors, "unknown method reported");

    const auto bad_struct = check("fn f() { let p = Missing { x: 1 }; }");
    test::check(bad_struct.lexical_errors, "unknown struct reported");

    const auto bad_variant = check("fn f() { let v = Missing::One(1); }");
    test::check(bad_variant.lexical_errors, "unknown variant reported");

    const auto trait_ok = check(
        "trait Draw { fn draw(&self, x: i32) -> i32; } "
        "struct P { v: i32 } "
        "impl Draw for P { fn draw(self: P, x: i32) -> i32 { x } }");
    test::check(!trait_ok.lexical_errors, "matching trait implementation type checks");

    const auto trait_missing = check(
        "trait Draw { fn draw(&self, x: i32) -> i32; } "
        "struct P { v: i32 } "
        "impl Draw for P { fn other(self: P) -> i32 { 1 } }");
    test::check(trait_missing.lexical_errors, "missing trait method reported");
    test::check(trait_missing.diagnostics.find("does not implement") != std::string::npos,
                "missing method diagnostic text");

    const auto trait_wrong = check(
        "trait Draw { fn draw(&self, x: i32) -> i32; } "
        "struct P { v: i32 } "
        "impl Draw for P { fn draw(self: P, x: f64) -> i32 { 1 } }");
    test::check(trait_wrong.lexical_errors, "wrong trait signature reported");

    const auto unknown_trait = check(
        "struct P { v: i32 } impl Missing for P { fn draw(self: P) -> i32 { 1 } }");
    test::check(unknown_trait.lexical_errors, "unknown trait reported");

    const auto private_field = check("struct P { x: i32 } fn f(p: P) -> i32 { p.x }");
    test::check(private_field.lexical_errors, "private field rejected outside impl");
    const auto private_method =
        check("struct P { pub x: i32 } impl P { fn hidden(self: P) -> i32 { 1 } } "
              "fn f(p: P) -> i32 { p.hidden() }");
    test::check(private_method.lexical_errors, "private method rejected outside impl");

    const auto bound_bad = check(
        "trait Draw { fn draw(self) -> i32 { 1 } } struct Q {} "
        "fn useit<T: Draw>(value: T) -> i32 { 1 } fn f() -> i32 { useit(Q {}) }");
    test::check(bound_bad.lexical_errors, "trait bound violation reported");

    const auto missing_assoc =
        check("trait Draw { type Item; } struct P {} impl Draw for P {}");
    test::check(missing_assoc.lexical_errors, "missing associated type reported");

    const auto inheritance = check(
        "struct B { pub x: i32 } class C extends B { y: i32 } "
        "impl B { pub fn get(self: B) -> i32 { 1 } } "
        "fn f(c: C) -> i32 { c.get() }");
    test::check(!inheritance.lexical_errors, "inherited field and method type check");

    const auto overloaded = check(
        "struct N { pub v: i32 } trait Addish { fn add(self, other: N) -> i32; } "
        "impl Addish for N { fn add(self: N, other: N) -> i32 { self.v + other.v } } "
        "fn f(a: N, b: N) -> i32 { a + b }");
    test::check(!overloaded.lexical_errors, "operator overload type checks");

    const auto associated_const =
        check("struct P {} impl P { const MAX: i32 = 9; } fn f() -> i32 { P::MAX }");
    test::check(!associated_const.lexical_errors, "associated constant type checks");

    const auto default_body =
        check("trait Draw { fn draw(self) -> i32 { 1 } }");
    test::check(!default_body.lexical_errors, "trait default body type checks");

    const auto polymorphic_print = check("fn main() { print(1); print(1.5); print(true); }");
    test::check(!polymorphic_print.lexical_errors, "print accepts any type");

    const auto trait_method_public = check(
        "trait Draw { fn draw(self) -> i32 { 1 } } struct P {} "
        "impl Draw for P {} fn f(p: P) -> i32 { p.draw() }");
    test::check(!trait_method_public.lexical_errors,
                "trait impl methods are public by default");

    return test::finish("typecheck_test");
}
