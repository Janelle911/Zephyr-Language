// ============================================================================
// File: src/ir/mir.hpp
// Purpose: Mid-level IR in SSA form with explicit control-flow labels
// ============================================================================
#pragma once

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "../support/diagnostic.hpp"
#include "../support/types.hpp"
#include "hir.hpp"

namespace zephyr::ir {

/// Integer constant.
struct MirConst {
    i64 value;
};
/// Floating point constant represented as bits.
struct MirFloat {
    f64 value;
};
/// String constant.
struct MirStr {
    std::string value;
};
/// SSA binary operation.
struct MirBinary {
    enum class Op { Add, Sub, Mul, Div, Mod, Eq, NotEq, Lt, Gt, LtEq, GtEq, And, Or };
    Op op;
    usize lhs;
    usize rhs;
    bool is_float = false;
};
/// Dynamic dispatch call using the receiver's concrete tag.
struct MirDispatch {
    std::string name;
    std::vector<usize> arguments;
};

/// Function call (or builtin print).
struct MirCall {
    std::string name;
    std::vector<usize> arguments;
};
/// SSA phi node: pairs of (value, predecessor label).
struct MirPhi {
    std::vector<std::pair<usize, usize>> incoming;
};
/// Unconditional jump.
struct MirJump {
    usize label;
};
/// Conditional jump.
struct MirBranch {
    usize condition;
    usize then_label;
    usize else_label;
};
/// Return a value.
struct MirReturn {
    usize value;
};
/// Marks the beginning of an inline closure body (arguments at slot base).
struct MirClosureEntry {
    usize base = 0;
    usize count = 0;
};

/// Create a closure value from captured SSA values.
struct MirMakeClosure {
    usize entry_label = 0;
    usize slot_base = 0;
    std::vector<usize> captured;
};

/// Call a closure value with explicit arguments.
struct MirCallClosure {
    usize callee = 0;
    std::vector<usize> arguments;
};

/// Numeric cast between integer and floating point.
struct MirCast {
    usize operand;
    bool to_float = false;
};

/// Struct construction with named fields.
struct MirStruct {
    std::string name;
    std::string parent;
    std::vector<std::pair<std::string, usize>> fields;
};

/// Enum variant construction.
struct MirVariant {
    std::string name;
    std::vector<usize> arguments;
};

/// Struct field read.
struct MirField {
    usize object;
    std::string field;
};

/// Unary operation on an SSA value.
struct MirUnary {
    enum class Op { Neg, Not, Ref, Deref };
    Op op;
    usize operand;
};

/// Array literal with element value ids.
struct MirNewArray {
    std::vector<usize> elements;
};

/// Read an array element.
struct MirIndex {
    usize object;
    usize index;
};

/// Write an array element.
struct MirSetIndex {
    usize object;
    usize index;
    usize value;
};

/// Allocate a mutable cell; result is the cell value id.
struct MirAlloc {};

/// Read the current value of a mutable cell.
struct MirLoadCell {
    usize cell;
};

/// Write a value into a mutable cell.
struct MirStoreCell {
    usize cell;
    usize value;
};

/// Label marker.
struct MirLabel {
    usize label;
};

using MirOp = std::variant<MirConst, MirFloat, MirStr, MirBinary, MirCall, MirPhi, MirJump,
                           MirBranch, MirReturn, MirLabel, MirAlloc, MirLoadCell, MirStoreCell,
                           MirUnary, MirNewArray, MirIndex, MirSetIndex, MirStruct, MirVariant,
                           MirField, MirClosureEntry, MirMakeClosure, MirCallClosure, MirCast,
                           MirDispatch>;

/// One MIR instruction; result is zero when the instruction defines no value.
struct MirInstr {
    usize result = 0;
    MirOp op;
    Span span;
};

/// A MIR function.
struct MirFunction {
    std::string name;
    std::vector<std::string> parameters;
    std::vector<MirInstr> instructions;
    usize value_count = 0;
    usize label_count = 0;
};

/// A MIR module.
struct MirModule {
    std::vector<MirFunction> functions;
};

/// Lower HIR into SSA-form MIR.
[[nodiscard]] MirModule lower_to_mir(const HirModule& module);

} // namespace zephyr::ir
