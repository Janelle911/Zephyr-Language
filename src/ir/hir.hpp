// ============================================================================
// File: src/ir/hir.hpp
// Purpose: High-level IR, close to the AST with attached types
// ============================================================================
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "../ast/ast.hpp"
#include "../support/diagnostic.hpp"
#include "../typecheck/infer.hpp"
#include "../typecheck/types.hpp"

namespace zephyr::ir {

struct HirExpr;

/// Integer constant.
struct HirConst {
    i64 value;
};
/// Floating point constant.
struct HirFloat {
    f64 value;
};
/// String constant.
struct HirStr {
    std::string value;
};
/// Boolean constant.
struct HirBool {
    bool value;
};
/// Variable reference.
struct HirVar {
    std::string name;
};
/// Binary operation.
struct HirBinary {
    enum class Op { Add, Sub, Mul, Div, Mod, Eq, NotEq, Lt, Gt, LtEq, GtEq, And, Or };
    Op op;
    std::unique_ptr<HirExpr> lhs;
    std::unique_ptr<HirExpr> rhs;
};
/// Function call.
struct HirCall {
    std::string callee;
    std::vector<HirExpr> arguments;
    bool is_closure = false;
    std::unique_ptr<HirExpr> closure_callee;
};
/// Conditional expression.
struct HirIf {
    std::unique_ptr<HirExpr> condition;
    std::unique_ptr<HirExpr> then_branch;
    std::unique_ptr<HirExpr> else_branch;
};
/// While loop.
struct HirWhile {
    std::unique_ptr<HirExpr> condition;
    std::unique_ptr<HirExpr> body;
};
/// Lexical binding with an explicit body scope.
struct HirLet {
    std::string name;
    std::unique_ptr<HirExpr> value;
    std::unique_ptr<HirExpr> body;
    bool is_mutable = false;
};

/// Assignment to a mutable binding.
struct HirAssign {
    std::string name;
    std::unique_ptr<HirExpr> value;
};

/// Loop break signal.
struct HirBreak {};

/// Loop continue signal.
struct HirContinue {};

/// Unary operation.
struct HirUnary {
    enum class Op { Neg, Not, Ref, Deref };
    Op op;
    std::unique_ptr<HirExpr> operand;
};

/// Array literal.
struct HirArray {
    std::vector<HirExpr> elements;
};

/// Index expression.
struct HirIndex {
    std::unique_ptr<HirExpr> object;
    std::unique_ptr<HirExpr> index;
};

/// Explicit numeric cast.
struct HirCast {
    std::unique_ptr<HirExpr> operand;
    std::string target_type;
};

/// Closure with captured variable names.
struct HirClosure {
    std::vector<std::string> parameters;
    std::vector<std::string> captured;
    std::unique_ptr<HirExpr> body;
};

/// Struct literal.
struct HirStruct {
    std::string name;
    std::string parent;
    std::vector<std::pair<std::string, HirExpr>> fields;
};

/// Enum variant construction.
struct HirVariant {
    std::string name;
    std::vector<HirExpr> arguments;
};

/// Struct field access.
struct HirField {
    std::unique_ptr<HirExpr> object;
    std::string name;
};

/// Index assignment.
struct HirSetIndex {
    std::unique_ptr<HirExpr> object;
    std::unique_ptr<HirExpr> index;
    std::unique_ptr<HirExpr> value;
};

/// Range-based for loop.
struct HirFor {
    std::string name;
    std::unique_ptr<HirExpr> start;
    std::unique_ptr<HirExpr> end;
    bool inclusive = false;
    std::unique_ptr<HirExpr> body;
};
/// Sequential expressions; the last one yields the block value.
struct HirBlock {
    std::vector<HirExpr> expressions;
};
/// Unit value.
struct HirUnit {};

using HirNode = std::variant<HirConst, HirFloat, HirStr, HirBool, HirVar, HirBinary, HirCall,
                             HirIf, HirWhile, HirLet, HirAssign, HirBreak, HirContinue, HirFor,
                             HirUnary, HirArray, HirIndex, HirSetIndex, HirStruct, HirVariant,
                             HirField, HirCast, HirClosure, HirBlock, HirUnit>;

/// HIR expression with source span and inferred type metadata.
struct HirExpr {
    HirNode node;
    Span span;
    std::optional<typecheck::Type> type;
};

/// Lowered function.
struct HirFunction {
    std::string name;
    std::vector<std::string> parameters;
    HirExpr body;
};

/// Lowered module.
struct HirModule {
    std::vector<HirFunction> functions;
};

/// Lower an AST module and its inferred types into HIR.
[[nodiscard]] HirModule lower_to_hir(const ast::Module& module,
                                     const typecheck::TypedProgram& typed);

} // namespace zephyr::ir
