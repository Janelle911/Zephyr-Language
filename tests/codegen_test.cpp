// ============================================================================
// File: tests/codegen_test.cpp
// Purpose: Unit tests for VM, WAT/x86 emitters and register allocation
// ============================================================================

#include <string>
#include <string_view>
#include <vector>

#include "../src/codegen/regalloc.hpp"
#include "../src/codegen/vm.hpp"
#include "../src/codegen/wasm_binary.hpp"
#include "../src/codegen/wat.hpp"
#include "../src/codegen/x86.hpp"
#include "../src/ir/hir.hpp"
#include "../src/ir/lir.hpp"
#include "../src/ir/mir.hpp"
#include "../src/lexer/lexer.hpp"
#include "../src/parser/parser.hpp"
#include "../src/typecheck/infer.hpp"
#include "harness.hpp"

namespace {

using namespace zephyr;
using namespace zephyr::codegen;
using namespace zephyr::ir;

SourceManager& manager() {
    static SourceManager sources;
    return sources;
}

ir::LirModule lower(std::string_view source) {
    const FileId file = manager().add("codegen_test.zy", std::string{source});
    DiagnosticBag diagnostics;
    lexer::Lexer lexer{manager(), file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    const ast::Module module = parser.parse_module().value_or(ast::Module{});
    typecheck::TypeChecker checker{manager(), file, diagnostics};
    const auto typed = checker.check(module);
    return lower_to_lir(lower_to_mir(lower_to_hir(module, typed)));
}

} // namespace

int main() {
    const ir::LirModule hello = lower("fn main() { print(\"Hello, Zephyr!\"); }");
    const VmOutput output = Vm{}.run(hello);
    test::check(output.ok, "VM terminates normally");
    test::check(output.text == "Hello, Zephyr!", "print does not add newline");

    const ir::LirModule arithmetic = lower("fn main() { print(1 + 2); }");
    const VmOutput numbers = Vm{}.run(arithmetic);
    test::check(numbers.text == "3", "VM evaluates addition");

    const ir::LirModule println = lower("fn main() { println(\"a\"); println(\"b\"); }");
    test::check(Vm{}.run(println).text == "a\nb\n", "println adds newline");

    const std::string wat = emit_wat(hello);
    test::check(wat.find("(module") != std::string::npos, "WAT module header");
    test::check(wat.find("(func $main") != std::string::npos, "WAT main function");
    test::check(wat.find("call $print") != std::string::npos, "WAT print call");
    test::check(wat.find("(export \"main\"") != std::string::npos, "WAT export");

    const std::string assembly = emit_x86(hello);
    test::check(assembly.find(".globl main") != std::string::npos, "x86 global symbol");
    test::check(assembly.find("pushq %rbp") != std::string::npos, "x86 prologue");
    test::check(assembly.find("call print_value") != std::string::npos, "x86 print call");
    test::check(assembly.find(".text") != std::string::npos, "x86 text section");
    test::check(assembly.find("print_value:") != std::string::npos,
                "x86 emits self-contained print runtime");

    const auto wasm = emit_wasm_binary(hello);
    const unsigned char magic[] = {0x00, 'a', 's', 'm', 0x01, 0x00, 0x00, 0x00};
    bool has_magic = wasm.size() >= 8U;
    for (usize index = 0; has_magic && index < 8U; ++index) {
        has_magic = wasm[index] == magic[index];
    }
    test::check(has_magic, "WASM binary has valid magic and version");

    const ir::LirModule branchy = lower("fn f(x: i32) -> i32 { if x > 0 { 1 } else { 0 } }");
    const auto branchy_wasm = emit_wasm_binary(branchy);
    bool structured = false;
    for (const u8 byte : branchy_wasm) {
        if (byte == 0x04 || byte == 0x05 || byte == 0x0C) {
            structured = true;
            break;
        }
    }
    test::check(structured, "WASM binary emits structured if/else/br");

    const ir::LirModule floats = lower("fn f() -> f64 { 1.5 + 2.5 }");
    const std::string float_wat = emit_wat(floats);
    const std::string float_asm = emit_x86(floats);
    test::check(float_wat.find("f64.add") != std::string::npos, "WAT emits f64.add");
    test::check(float_asm.find("addsd") != std::string::npos, "x86 emits addsd");

    ir::LirFunction pressured;
    pressured.name = "pressure";
    pressured.slot_count = 9;
    for (u32 slot = 0; slot < 9; ++slot) {
        pressured.instructions.push_back(ir::LirInstr{ir::LirOp::Push, 0, 0.0, "", slot, 0, 0, 0, {}, Span{}});
        pressured.instructions.push_back(ir::LirInstr{ir::LirOp::Store, 0, 0.0, "", slot, 0, 0, 0, {}, Span{}});
    }
    for (u32 slot = 0; slot < 9; ++slot) {
        pressured.instructions.push_back(ir::LirInstr{ir::LirOp::Load, 0, 0.0, "", slot, 0, 0, 0, {}, Span{}});
        pressured.instructions.push_back(ir::LirInstr{ir::LirOp::Nop, 0, 0.0, "", 0, 0, 0, 0, {}, Span{}});
    }
    const Allocation allocation = linear_scan(pressured);
    test::check(allocation.spill_count >= 1U, "linear scan spills under pressure");
    usize assigned = 0;
    for (const std::string& name : allocation.registers) {
        if (!name.empty()) {
            ++assigned;
        }
    }
    test::check(assigned == 8U, "linear scan uses all eight registers");

    return test::finish("codegen_test");
}
