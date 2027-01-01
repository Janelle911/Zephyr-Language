// ============================================================================
// File: src/optimize/passes.hpp
// Purpose: Built-in MIR optimization passes
// ============================================================================
#pragma once

#include "../ir/mir.hpp"

namespace zephyr::optimize {

/// Replace binary operations with constant operands by constants.
void constant_fold(ir::MirModule& module);

/// Remove instructions whose SSA results are never used.
void dead_code_elimination(ir::MirModule& module);

/// Reuse an earlier identical computation within a basic block.
void common_subexpression_elimination(ir::MirModule& module);

/// Inline small side-effect-free user functions at call sites.
void inline_small_functions(ir::MirModule& module);

/// Move loop-invariant computations out of loop bodies.
void loop_invariant_code_motion(ir::MirModule& module);

/// Promote non-escaping mutable cells back into SSA values.
void cell_promotion(ir::MirModule& module);

} // namespace zephyr::optimize
