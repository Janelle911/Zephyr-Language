// ============================================================================
// File: src/ir/dump.hpp
// Purpose: Textual dumps of HIR, MIR and LIR for the `zephyr ir` command
// ============================================================================
#pragma once

#include <string>

#include "hir.hpp"
#include "lir.hpp"
#include "mir.hpp"

namespace zephyr::ir {

/// Render HIR as indented text.
[[nodiscard]] std::string dump_hir(const HirModule& module);

/// Render MIR instructions line by line.
[[nodiscard]] std::string dump_mir(const MirModule& module);

/// Render LIR instructions line by line.
[[nodiscard]] std::string dump_lir(const LirModule& module);

} // namespace zephyr::ir
