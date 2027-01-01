// ============================================================================
// File: src/codegen/wat.cpp
// Purpose: WAT emitter implementation
// ============================================================================

#include "wat.hpp"

#include <string_view>

#include "../support/format.hpp"

namespace zephyr::codegen {
namespace {

[[nodiscard]] std::string_view op_name(ir::LirOp op) {
    switch (op) {
    case ir::LirOp::Add: return "i64.add";
    case ir::LirOp::Sub: return "i64.sub";
    case ir::LirOp::Mul: return "i64.mul";
    case ir::LirOp::Div: return "i64.div_s";
    case ir::LirOp::Mod: return "i64.rem_s";
    case ir::LirOp::Eq: return "i64.eq";
    case ir::LirOp::NotEq: return "i64.ne";
    case ir::LirOp::Lt: return "i64.lt_s";
    case ir::LirOp::Gt: return "i64.gt_s";
    case ir::LirOp::LtEq: return "i64.le_s";
    case ir::LirOp::GtEq: return "i64.ge_s";
    case ir::LirOp::And: return "i64.and";
    case ir::LirOp::Or: return "i64.or";
    case ir::LirOp::FAdd: return "f64.add";
    case ir::LirOp::FSub: return "f64.sub";
    case ir::LirOp::FMul: return "f64.mul";
    case ir::LirOp::FDiv: return "f64.div";
    case ir::LirOp::FEq: return "f64.eq";
    case ir::LirOp::FNotEq: return "f64.ne";
    case ir::LirOp::FLt: return "f64.lt";
    case ir::LirOp::FGt: return "f64.gt";
    case ir::LirOp::FLtEq: return "f64.le";
    case ir::LirOp::FGtEq: return "f64.ge";
    default: return "nop";
    }
}

} // namespace

std::string emit_wat(const ir::LirModule& module) {
    std::string output = "(module\n  (import \"env\" \"print\" (func $print (param i64)))\n";
    for (const ir::LirFunction& function : module.functions) {
        output += zephyr::format("  (func ${} (result i64)\n", function.name);
        output += "    (local $fscratch i64)\n";
        for (u32 slot = 1; slot < function.slot_count; ++slot) {
            output += zephyr::format("    (local $s{} i64)\n", slot);
        }
        for (const ir::LirInstr& instruction : function.instructions) {
            switch (instruction.op) {
            case ir::LirOp::Push:
                output += zephyr::format("    i64.const {}\n", instruction.immediate);
                break;
            case ir::LirOp::PushStr:
                output += zephyr::format("    ;; string: {}\n    i64.const 0\n", instruction.text);
                break;
            case ir::LirOp::PushFloat:
                output += zephyr::format("    f64.const {}\n    i64.reinterpret_f64\n",
                                         instruction.floating);
                break;
            case ir::LirOp::Load:
                output += zephyr::format("    local.get $s{}\n", instruction.slot);
                break;
            case ir::LirOp::Store:
                output += zephyr::format("    local.set $s{}\n", instruction.slot);
                break;
            case ir::LirOp::Call:
                output += zephyr::format("    call ${}\n", instruction.text);
                break;
            case ir::LirOp::Print:
            case ir::LirOp::Println:
                output += "    call $print\n";
                break;
            case ir::LirOp::Jump:
                output += zephyr::format("    ;; jump to L{}\n    br 0\n", instruction.target);
                break;
            case ir::LirOp::JumpIfFalse:
                output += zephyr::format("    ;; br_if L{}\n", instruction.target);
                break;
            case ir::LirOp::Return:
                output += "    return\n";
                break;
            case ir::LirOp::Nop:
                output += "    nop\n";
                break;
            default: {
                const std::string_view operation = op_name(instruction.op);
                const bool is_float = instruction.op >= ir::LirOp::FAdd &&
                                      instruction.op <= ir::LirOp::FGtEq;
                if (is_float) {
                    const bool comparison = instruction.op >= ir::LirOp::FEq &&
                                            instruction.op <= ir::LirOp::FGtEq;
                    output += "    local.set $fscratch\n"
                              "    f64.reinterpret_i64\n"
                              "    local.get $fscratch\n"
                              "    f64.reinterpret_i64\n";
                    output += zephyr::format("    {}\n", operation);
                    output += comparison ? "    i64.extend_i32_u\n"
                                         : "    i64.reinterpret_f64\n";
                } else {
                    output += zephyr::format("    {}\n", operation);
                }
                break;
            }
            }
        }
        output += "  )\n";
    }
    for (const ir::LirFunction& function : module.functions) {
        output += zephyr::format("  (export \"{}\" (func ${}))\n", function.name, function.name);
    }
    output += ")\n";
    return output;
}

} // namespace zephyr::codegen
