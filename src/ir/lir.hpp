// ============================================================================
// File: src/ir/lir.hpp
// Purpose: Low-level stack/register IR consumed by codegen and the VM
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "../support/diagnostic.hpp"
#include "../support/types.hpp"
#include "mir.hpp"

namespace zephyr::ir {

/// LIR operations; each value is held in a virtual slot.
enum class LirOp : u8 {
    Push,
    PushStr,
    Load,
    Store,
    Alloc,
    LoadCell,
    StoreCell,
    Neg,
    Not,
    MakeRef,
    Deref,
    NewArray,
    Index,
    SetIndex,
    NewStruct,
    NewVariant,
    GetField,
    MakeClosure,
    CallClosure,
    PushFloat,
    FAdd,
    FSub,
    FMul,
    FDiv,
    FEq,
    FNotEq,
    FLt,
    FGt,
    FLtEq,
    FGtEq,
    IntToFloat,
    FloatToInt,
    DispatchCall,
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Eq,
    NotEq,
    Lt,
    Gt,
    LtEq,
    GtEq,
    And,
    Or,
    Call,
    Print,
    Println,
    Jump,
    JumpIfFalse,
    Return,
    Nop,
};

/// One LIR instruction.
struct LirInstr {
    LirOp op = LirOp::Nop;
    i64 immediate = 0;  ///< Push operand.
    f64 floating = 0.0; ///< PushFloat operand.
    std::string text;   ///< PushStr payload or Call callee.
    u32 slot = 0;       ///< Load/Store slot.
    u32 argc = 0;       ///< Call argument count.
    usize label = 0;    ///< Symbolic jump target before patching.
    usize target = 0;   ///< Patched instruction index.
    std::vector<std::string> field_names; ///< Struct field names.
    Span span;
};

/// A lowered function.
struct LirFunction {
    std::string name;
    u32 slot_count = 0;
    std::vector<LirInstr> instructions;
};

/// A lowered module.
struct LirModule {
    std::vector<LirFunction> functions;
};

/// Lower SSA MIR into LIR.
[[nodiscard]] LirModule lower_to_lir(const MirModule& module);

} // namespace zephyr::ir
