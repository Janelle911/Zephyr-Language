// ============================================================================
// File: src/codegen/x86.hpp
// Purpose: x86-64 AT&T syntax emitter from LIR
// ============================================================================
#pragma once

#include <string>

#include "../ir/lir.hpp"

namespace zephyr::codegen {

/// Emit x86-64 assembly in AT&T syntax.
[[nodiscard]] std::string emit_x86(const ir::LirModule& module);

} // namespace zephyr::codegen
