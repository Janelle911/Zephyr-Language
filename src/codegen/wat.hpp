// ============================================================================
// File: src/codegen/wat.hpp
// Purpose: WAT (WebAssembly text) emitter from LIR
// ============================================================================
#pragma once

#include <string>

#include "../ir/lir.hpp"

namespace zephyr::codegen {

/// Emit a WAT module for the given LIR program.
[[nodiscard]] std::string emit_wat(const ir::LirModule& module);

} // namespace zephyr::codegen
