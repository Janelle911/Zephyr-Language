// ============================================================================
// File: tests/ir_test.cpp
// Purpose: Unit tests for HIR, SSA MIR and LIR lowering
// ============================================================================

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "../src/ir/hir.hpp"
#include "../src/ir/lir.hpp"
#include "../src/ir/mir.hpp"
#include "../src/lexer/lexer.hpp"
#include "../src/parser/parser.hpp"
#include "../src/typecheck/infer.hpp"
#include "harness.hpp"

namespace {

using namespace zephyr;
using namespace zephyr::ir;

SourceManager& manager() {
    static SourceManager sources;
    return sources;
}

struct Lowered {
    HirModule hir;
    MirModule mir;
    LirModule lir;
};

Lowered lower(std::string_view source) {
    const FileId file = manager().add("ir_test.zy", std::string{source});
    DiagnosticBag diagnostics;
    lexer::Lexer lexer{manager(), file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    const ast::Module module = parser.parse_module().value_or(ast::Module{});
    typecheck::TypeChecker checker{manager(), file, diagnostics};
    const auto typed = checker.check(module);
    HirModule hir = lower_to_hir(module, typed);
    MirModule mir = lower_to_mir(hir);
    LirModule lir = lower_to_lir(mir);
    return Lowered{std::move(hir), std::move(mir), std::move(lir)};
}

template <class T>
usize count_mir(const MirFunction& function) {
    return static_cast<usize>(std::count_if(function.instructions.begin(),
                                            function.instructions.end(),
                                            [](const MirInstr& item) {
                                                return std::holds_alternative<T>(item.op);
                                            }));
}

template <class T>
usize count_lir(const LirFunction& function, T expected) {
    return static_cast<usize>(std::count_if(function.instructions.begin(),
                                            function.instructions.end(),
                                            [expected](const LirInstr& item) {
                                                return item.op == expected;
                                            }));
}

} // namespace

int main() {
    const Lowered simple = lower("fn main() { let x = 1 + 2; print(\"Hello, Zephyr!\"); }");
    test::check(simple.hir.functions.size() == 1U, "HIR function produced");
    test::check(simple.hir.functions[0].name == "main", "HIR function name");
    test::check(simple.mir.functions.size() == 1U, "MIR function produced");
    const auto& mir = simple.mir.functions[0];
    test::check(count_mir<MirConst>(mir) >= 3U, "MIR constants emitted");
    test::check(count_mir<MirBinary>(mir) >= 1U, "MIR binary emitted");
    test::check(count_mir<MirCall>(mir) >= 1U, "MIR call emitted");
    test::check(count_mir<MirReturn>(mir) == 1U, "MIR return emitted");

    std::vector<usize> results;
    for (const MirInstr& item : mir.instructions) {
        if (item.result != 0U) {
            results.push_back(item.result);
        }
    }
    const auto sorted = results;
    std::vector<usize> unique = sorted;
    std::sort(unique.begin(), unique.end());
    unique.erase(std::unique(unique.begin(), unique.end()), unique.end());
    test::check(unique.size() == results.size(), "MIR results are unique (SSA)");

    const auto& lir = simple.lir.functions[0];
    test::check(count_lir(lir, LirOp::Add) >= 1U, "LIR add emitted");
    test::check(count_lir(lir, LirOp::Print) == 1U, "LIR print emitted");
    test::check(count_lir(lir, LirOp::Return) == 1U, "LIR return emitted");
    test::check(count_lir(lir, LirOp::Store) >= 3U, "LIR stores emitted");

    const Lowered branches = lower("fn f(x: i32) -> i32 { if x > 0 { 1 } else { 2 } }");
    const auto& branch_mir = branches.mir.functions[0];
    test::check(count_mir<MirPhi>(branch_mir) == 1U, "if lowering emits SSA phi");
    test::check(count_mir<MirBranch>(branch_mir) == 1U, "if lowering emits branch");
    test::check(count_lir(branches.lir.functions[0], LirOp::JumpIfFalse) == 1U,
                "LIR conditional jump");

    const Lowered loops = lower("fn f() { while true { break; } }");
    test::check(count_mir<MirJump>(loops.mir.functions[0]) >= 2U, "loop emits jumps");

    return test::finish("ir_test");
}
