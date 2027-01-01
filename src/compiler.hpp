// ============================================================================
// File: src/compiler.hpp
// Purpose: Full pipeline driver used by the CLI
// ============================================================================
#pragma once

#include <string>
#include <string_view>

#include "ast/ast.hpp"
#include "ir/hir.hpp"
#include "ir/lir.hpp"
#include "ir/mir.hpp"
#include "support/diagnostic.hpp"
#include "typecheck/infer.hpp"

namespace zephyr {

/// Every stage of one compilation.
struct CompileResult {
    ast::Module ast_module;             ///< Parsed AST.
    typecheck::TypedProgram typed;      ///< Inferred expression types.
    ir::HirModule hir;                  ///< High-level IR.
    ir::MirModule mir;                  ///< SSA mid-level IR.
    ir::LirModule lir;                  ///< Low-level IR.
    bool ok = false;                    ///< True when no diagnostics were errors.
};

/// Owns source buffers and drives the complete compiler pipeline.
class Compiler {
public:
    SourceManager sources;    ///< Registered source buffers.
    DiagnosticBag diagnostics; ///< Errors and warnings from all stages.

    /// Compile an in-memory source buffer.
    [[nodiscard]] CompileResult compile_source(std::string_view source, std::string_view name);

    /// Read and compile a file from disk.
    [[nodiscard]] CompileResult compile_file(std::string_view path);
};

} // namespace zephyr
