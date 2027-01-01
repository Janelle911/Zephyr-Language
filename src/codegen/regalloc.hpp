// ============================================================================
// File: src/codegen/regalloc.hpp
// Purpose: Linear-scan register allocation for LIR slots
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "../ir/lir.hpp"

namespace zephyr::codegen {

/// Register assignment for every virtual slot; empty means spilled to stack.
struct Allocation {
    std::vector<std::string> registers; ///< Physical register name per slot.
    usize spill_count = 0;              ///< Number of spilled slots.
};

/// Allocate physical registers using a linear scan over slot live intervals.
[[nodiscard]] Allocation linear_scan(const ir::LirFunction& function);

} // namespace zephyr::codegen
