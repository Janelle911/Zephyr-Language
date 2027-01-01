// ============================================================================
// File: src/ir/hir_lower.hpp
// Purpose: AST to HIR lowering class declaration (shared by hir.cpp and hir_expr.cpp)
// ============================================================================
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <unordered_set>

#include "hir.hpp"

namespace zephyr::ir::detail {

/// Mapping from AST binary operators to HIR operators.
[[nodiscard]] std::optional<HirBinary::Op> binary_op(ast::BinaryExpr::Op op);

/// Lowers one AST module into HIR, using inferred types as metadata.
class AstToHir {
public:
    AstToHir(const ast::Module& module, const typecheck::TypedProgram& typed);

    [[nodiscard]] HirModule lower();

private:
    [[nodiscard]] HirExpr make(const Span& span, HirNode node,
                               const ast::Expr* source = nullptr) const;
    [[nodiscard]] HirExpr make(const Span& span, HirNode node, const ast::Expr& source) const;
    [[nodiscard]] std::unique_ptr<HirExpr> block(const ast::BlockExpr& source);
    [[nodiscard]] static std::string callee_name(const ast::Expr& callee);
    [[nodiscard]] HirExpr expression(const ast::Expr& source);

    const ast::Module& module_;
    const typecheck::TypedProgram& typed_;
    usize temp_counter_ = 0;
    std::unordered_set<std::string> closure_names_;
};

} // namespace zephyr::ir::detail
