// ============================================================================
// File: tests/optimize_test.cpp
// Purpose: Unit tests for optimization passes and pass manager
// ============================================================================

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "../src/ir/hir.hpp"
#include "../src/ir/mir.hpp"
#include "../src/lexer/lexer.hpp"
#include "../src/optimize/pass.hpp"
#include "../src/optimize/passes.hpp"
#include "../src/parser/parser.hpp"
#include "../src/support/assert.hpp"
#include "../src/typecheck/infer.hpp"
#include "harness.hpp"

namespace {

using namespace zephyr;
using namespace zephyr::ir;
using namespace zephyr::optimize;

SourceManager& manager() {
    static SourceManager sources;
    return sources;
}

MirModule lower(std::string_view source) {
    const FileId file = manager().add("optimize_test.zy", std::string{source});
    DiagnosticBag diagnostics;
    lexer::Lexer lexer{manager(), file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    const ast::Module module = parser.parse_module().value_or(ast::Module{});
    typecheck::TypeChecker checker{manager(), file, diagnostics};
    const auto typed = checker.check(module);
    return lower_to_mir(lower_to_hir(module, typed));
}

template <class T>
usize count(const MirFunction& function) {
    return static_cast<usize>(std::count_if(function.instructions.begin(),
                                            function.instructions.end(),
                                            [](const MirInstr& item) {
                                                return std::holds_alternative<T>(item.op);
                                            }));
}

} // namespace

int main() {
    MirModule folded = lower("fn f() -> i32 { 1 + 2 }");
    test::check(count<MirBinary>(folded.functions[0]) == 1U, "unoptimized binary present");
    constant_fold(folded);
    test::check(count<MirBinary>(folded.functions[0]) == 0U, "constant folding removes binary");
    bool has_three = false;
    for (const MirInstr& item : folded.functions[0].instructions) {
        const auto* value = std::get_if<MirConst>(&item.op);
        if (value != nullptr && value->value == 3) {
            has_three = true;
        }
    }
    test::check(has_three, "folded constant value is 3");

    MirModule dead = lower("fn f() { let unused = 1 + 2; 0 }");
    const usize before = dead.functions[0].instructions.size();
    dead_code_elimination(dead);
    test::check(dead.functions[0].instructions.size() < before, "DCE removes dead instructions");
    test::check(count<MirBinary>(dead.functions[0]) == 0U, "DCE removes unused binary");

    MirModule shared = lower("fn f() -> i32 { let a = 1 + 2; let b = 1 + 2; a + b }");
    const usize binaries_before = count<MirBinary>(shared.functions[0]);
    common_subexpression_elimination(shared);
    test::check(count<MirBinary>(shared.functions[0]) < binaries_before, "CSE reuses computation");

    MirModule calls = lower("fn add(x: i32, y: i32) -> i32 { x + y } fn f() -> i32 { add(2, 3) }");
    test::check(count<MirCall>(calls.functions[1]) == 1U, "call present before inlining");
    inline_small_functions(calls);
    test::check(count<MirCall>(calls.functions[1]) == 0U, "inlining removes call");
    test::check(count<MirBinary>(calls.functions[1]) >= 1U, "inlined body contains addition");

    MirFunction loop;
    loop.name = "loop";
    loop.value_count = 4;
    loop.label_count = 1;
    loop.instructions.push_back(MirInstr{1, MirConst{10}, Span{}});
    loop.instructions.push_back(MirInstr{0, MirLabel{0}, Span{}});
    loop.instructions.push_back(MirInstr{2, MirBinary{MirBinary::Op::Add, 1, 1}, Span{}});
    loop.instructions.push_back(MirInstr{0, MirJump{0}, Span{}});
    loop.instructions.push_back(MirInstr{0, MirReturn{2}, Span{}});
    MirModule loops;
    loops.functions.push_back(loop);
    loop_invariant_code_motion(loops);
    test::check(loops.functions[0].instructions[2].result == 2U,
                "loop-invariant computation hoisted after header");

    MirFunction cell_function;
    cell_function.name = "cell";
    cell_function.value_count = 4;
    cell_function.instructions.push_back(MirInstr{1, MirConst{7}, Span{}});
    cell_function.instructions.push_back(MirInstr{2, MirAlloc{}, Span{}});
    cell_function.instructions.push_back(MirInstr{0, MirStoreCell{2, 1}, Span{}});
    cell_function.instructions.push_back(MirInstr{3, MirLoadCell{2}, Span{}});
    cell_function.instructions.push_back(MirInstr{0, MirReturn{3}, Span{}});
    MirModule cell_module;
    cell_module.functions.push_back(cell_function);
    cell_promotion(cell_module);
    test::check(count<MirAlloc>(cell_module.functions[0]) == 0U, "cell promotion removes alloc");
    test::check(count<MirLoadCell>(cell_module.functions[0]) == 0U, "cell promotion removes load");
    test::check(count<MirStoreCell>(cell_module.functions[0]) == 0U,
                "cell promotion removes store");
    bool returned_value = false;
    for (const MirInstr& item : cell_module.functions[0].instructions) {
        if (const auto* ret = std::get_if<MirReturn>(&item.op)) {
            returned_value = ret->value == 1U;
        }
    }
    test::check(returned_value, "cell promotion rewrites uses to stored SSA value");

    PassManager pipeline = default_pipeline();
    MirModule module = lower("fn f() -> i32 { 1 + 2 }");
    pipeline.run(module);
    const std::vector<std::string> expected{"constant_fold", "cse", "inline", "licm",
                                            "cell_promotion", "dce"};
    test::check(pipeline.order() == expected, "pass manager resolves dependencies");

    bool cycle_thrown = false;
    PassManager cyclic;
    cyclic.add(Pass{"a", {"b"}, [](MirModule&) {}});
    cyclic.add(Pass{"b", {"a"}, [](MirModule&) {}});
    try {
        cyclic.run(module);
    } catch (const InternalError&) {
        cycle_thrown = true;
    }
    test::check(cycle_thrown, "pass manager detects dependency cycles");

    bool missing_thrown = false;
    PassManager missing;
    missing.add(Pass{"a", {"unknown"}, [](MirModule&) {}});
    try {
        missing.run(module);
    } catch (const InternalError&) {
        missing_thrown = true;
    }
    test::check(missing_thrown, "pass manager rejects unknown dependencies");

    PassManager empty;
    empty.run(module);
    test::check(empty.order().empty(), "empty pipeline is valid");

    return test::finish("optimize_test");
}
