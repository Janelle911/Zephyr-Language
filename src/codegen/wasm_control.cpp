// ============================================================================
// File: src/codegen/wasm_control.cpp
// Purpose: Structured control-flow analysis for WASM emission
// ============================================================================

#include "wasm_control.hpp"

#include <vector>

namespace zephyr::codegen {

std::vector<WasmLabel> wasm_label_ranges(const ir::LirFunction& function) {
    std::vector<WasmLabel> ranges;
    const usize count = function.instructions.size();
    for (usize index = 0; index < count; ++index) {
        if (function.instructions[index].op != ir::LirOp::Nop ||
            function.instructions[index].text != "$label") {
            continue;
        }
        WasmLabel range;
        range.start = index;
        range.end = count;
        for (usize next = index + 1U; next < count; ++next) {
            if (function.instructions[next].op == ir::LirOp::Nop &&
                function.instructions[next].text == "$label") {
                range.end = next;
                break;
            }
        }
        ranges.push_back(range);
    }
    return ranges;
}

bool is_jump(const ir::LirInstr& instruction) {
    return instruction.op == ir::LirOp::Jump || instruction.op == ir::LirOp::JumpIfFalse;
}

} // namespace zephyr::codegen
