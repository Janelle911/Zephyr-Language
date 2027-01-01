// ============================================================================
// File: src/codegen/wasm_binary.hpp
// Purpose: Minimal hand-written WASM binary encoder from LIR
// ============================================================================
#pragma once

#include <vector>

#include "../ir/lir.hpp"
#include "../support/types.hpp"

namespace zephyr::codegen {

/// Encode the LIR module as a WebAssembly 1.0 binary module.
[[nodiscard]] std::vector<u8> emit_wasm_binary(const ir::LirModule& module);

} // namespace zephyr::codegen
