// ============================================================================
// File: src/codegen/wasm_control.hpp
// Purpose: Structured control-flow lowering helpers for the WASM encoder
// ============================================================================
#pragma once

#include <vector>

#include "../ir/lir.hpp"
#include "../support/types.hpp"

namespace zephyr::codegen {

/// Info about one symbolic label lowered into a structured WASM block.
struct WasmLabel {
    usize start = 0;  ///< Instruction index of the label marker.
    usize end = 0;    ///< Instruction index where the block closes.
};

/// Find label ranges: every label closes at the next label or function end.
[[nodiscard]] std::vector<WasmLabel> wasm_label_ranges(const ir::LirFunction& function);

/// True when instruction is a jump targeting one of the labels.
[[nodiscard]] bool is_jump(const ir::LirInstr& instruction);

} // namespace zephyr::codegen
