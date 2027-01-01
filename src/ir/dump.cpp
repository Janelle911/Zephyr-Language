// ============================================================================
// File: src/ir/dump.cpp
// Purpose: IR dump implementation
// ============================================================================

#include "dump.hpp"

#include <string>

#include "../support/format.hpp"
#include "../support/visitor.hpp"

namespace zephyr::ir {
namespace {

std::string hir_node(const HirExpr& expression, i32 indent) {
    const std::string padding(indent > 0 ? static_cast<usize>(indent * 2) : 0U, ' ');
    return std::visit(
        Overloaded{
            [&](const HirConst& value) { return zephyr::format("{}const {}\n", padding, value.value); },
            [&](const HirFloat& value) { return zephyr::format("{}float {}\n", padding, value.value); },
            [&](const HirStr& value) { return zephyr::format("{}str \"{}\"\n", padding, value.value); },
            [&](const HirBool& value) { return zephyr::format("{}bool {}\n", padding, value.value); },
            [&](const HirVar& value) { return zephyr::format("{}var {}\n", padding, value.name); },
            [&](const HirBinary& value) {
                return padding + "binary\n" + hir_node(*value.lhs, indent + 1) +
                       hir_node(*value.rhs, indent + 1);
            },
            [&](const HirCall& value) {
                std::string result = zephyr::format("{}call {}\n", padding, value.callee);
                for (const HirExpr& argument : value.arguments) {
                    result += hir_node(argument, indent + 1);
                }
                return result;
            },
            [&](const HirIf& value) {
                std::string result = padding + "if\n" + hir_node(*value.condition, indent + 1);
                result += hir_node(*value.then_branch, indent + 1);
                if (value.else_branch != nullptr) {
                    result += hir_node(*value.else_branch, indent + 1);
                }
                return result;
            },
            [&](const HirWhile& value) {
                return padding + "while\n" + hir_node(*value.condition, indent + 1) +
                       hir_node(*value.body, indent + 1);
            },
            [&](const HirLet& value) {
                return zephyr::format("{}let {}{}\n", padding,
                                      value.is_mutable ? "mut " : "", value.name) +
                       hir_node(*value.value, indent + 1) + hir_node(*value.body, indent + 1);
            },
            [&](const HirAssign& value) {
                return zephyr::format("{}assign {}\n", padding, value.name) +
                       hir_node(*value.value, indent + 1);
            },
            [&](const HirBreak&) { return padding + "break\n"; },
            [&](const HirContinue&) { return padding + "continue\n"; },
            [&](const HirFor& value) {
                std::string result = zephyr::format("{}for {} in {}\n", padding, value.name,
                                                    value.inclusive ? "..=" : "..");
                result += hir_node(*value.start, indent + 1) + hir_node(*value.end, indent + 1) +
                          hir_node(*value.body, indent + 1);
                return result;
            },
            [&](const HirBlock& value) {
                std::string result = padding + "block\n";
                for (const HirExpr& item : value.expressions) {
                    result += hir_node(item, indent + 1);
                }
                return result;
            },
            [&](const HirUnary& value) {
                const std::string names[] = {"neg", "not", "ref", "deref"};
                return zephyr::format("{}unary {}\n", padding,
                                      names[static_cast<usize>(value.op)]) +
                       hir_node(*value.operand, indent + 1);
            },
            [&](const HirArray& value) {
                std::string result = padding + "array\n";
                for (const HirExpr& item : value.elements) {
                    result += hir_node(item, indent + 1);
                }
                return result;
            },
            [&](const HirIndex& value) {
                return padding + "index\n" + hir_node(*value.object, indent + 1) +
                       hir_node(*value.index, indent + 1);
            },
            [&](const HirSetIndex& value) {
                return padding + "set_index\n" + hir_node(*value.object, indent + 1) +
                       hir_node(*value.index, indent + 1) + hir_node(*value.value, indent + 1);
            },
            [&](const HirStruct& value) {
                std::string result = zephyr::format("{}struct {}\n", padding, value.name);
                for (const auto& [name, item] : value.fields) {
                    result += zephyr::format("{}  {}: \n", padding, name) +
                              hir_node(item, indent + 2);
                }
                return result;
            },
            [&](const HirVariant& value) {
                std::string result = zephyr::format("{}variant {}\n", padding, value.name);
                for (const HirExpr& item : value.arguments) {
                    result += hir_node(item, indent + 1);
                }
                return result;
            },
            [&](const HirField& value) {
                return padding + "field " + value.name + "\n" + hir_node(*value.object, indent + 1);
            },
            [&](const HirClosure& value) {
                std::string result = zephyr::format("{}closure ({}) capture {}\n", padding,
                                                    value.parameters.empty()
                                                        ? ""
                                                        : "params",
                                                    value.captured.empty()
                                                        ? ""
                                                        : "yes");
                result += hir_node(*value.body, indent + 1);
                return result;
            },
            [&](const HirCast& value) {
                return zephyr::format("{}cast {}\n", padding, value.target_type) +
                       hir_node(*value.operand, indent + 1);
            },
            [&](const HirUnit&) { return padding + "unit\n"; },
        },
        expression.node);
}

} // namespace

std::string dump_hir(const HirModule& module) {
    std::string output;
    for (const HirFunction& function : module.functions) {
        output += zephyr::format("hir fn {}\n", function.name);
        output += hir_node(function.body, 1);
    }
    return output;
}

std::string dump_mir(const MirModule& module) {
    std::string output;
    for (const MirFunction& function : module.functions) {
        output += zephyr::format("mir fn {} (values: {}, labels: {})\n", function.name,
                                 function.value_count, function.label_count);
        for (const MirInstr& instruction : function.instructions) {
            const std::string op = std::visit(
                Overloaded{
                    [&](const MirConst& value) { return zephyr::format("const {}", value.value); },
                    [&](const MirFloat& value) { return zephyr::format("float {}", value.value); },
                    [&](const MirStr& value) { return zephyr::format("str \"{}\"", value.value); },
                    [&](const MirBinary& value) {
                        return zephyr::format("binary v{} v{}", value.lhs, value.rhs);
                    },
                    [&](const MirCall& value) {
                        std::string result = zephyr::format("call {}", value.name);
                        for (const usize argument : value.arguments) {
                            result += zephyr::format(" v{}", argument);
                        }
                        return result;
                    },
                    [&](const MirPhi& value) {
                        std::string result = std::string{"phi"};
                        for (const auto& [entry, label] : value.incoming) {
                            result += zephyr::format(" [v{} L{}]", entry, label);
                        }
                        return result;
                    },
                    [&](const MirJump& value) { return zephyr::format("jump L{}", value.label); },
                    [&](const MirBranch& value) {
                        return zephyr::format("branch v{} L{} L{}", value.condition,
                                              value.then_label, value.else_label);
                    },
                    [&](const MirReturn& value) { return zephyr::format("return v{}", value.value); },
                    [&](const MirLabel& value) { return zephyr::format("label L{}", value.label); },
                    [&](const MirStruct& value) {
                        std::string result = zephyr::format("struct {}", value.name);
                        for (const auto& [name, item] : value.fields) {
                            result += zephyr::format(" {}:v{}", name, item);
                        }
                        return result;
                    },
                    [&](const MirVariant& value) {
                        std::string result = zephyr::format("variant {}", value.name);
                        for (const usize argument : value.arguments) {
                            result += zephyr::format(" v{}", argument);
                        }
                        return result;
                    },
                    [&](const MirField& value) {
                        return zephyr::format("field v{} {}", value.object, value.field);
                    },
                    [&](const MirClosureEntry& value) {
                        return zephyr::format("closure_entry base=v{} count={}", value.base,
                                              value.count);
                    },
                    [&](const MirMakeClosure& value) {
                        std::string result = zephyr::format("make_closure L{} base=v{}",
                                                            value.entry_label, value.slot_base);
                        for (const usize captured : value.captured) {
                            result += zephyr::format(" v{}", captured);
                        }
                        return result;
                    },
                    [&](const MirCallClosure& value) {
                        std::string result = zephyr::format("call_closure v{}", value.callee);
                        for (const usize argument : value.arguments) {
                            result += zephyr::format(" v{}", argument);
                        }
                        return result;
                    },
                    [&](const MirDispatch& value) {
                        std::string result = zephyr::format("dispatch {}", value.name);
                        for (const usize argument : value.arguments) {
                            result += zephyr::format(" v{}", argument);
                        }
                        return result;
                    },
                    [&](const MirCast& value) {
                        return zephyr::format("cast {} to_float={}", value.operand,
                                              value.to_float ? 1 : 0);
                    },
                    [&](const MirAlloc&) { return std::string{"alloc"}; },
                    [&](const MirLoadCell& value) {
                        return zephyr::format("load_cell v{}", value.cell);
                    },
                    [&](const MirStoreCell& value) {
                        return zephyr::format("store_cell v{} v{}", value.cell, value.value);
                    },
                    [&](const MirUnary& value) {
                        const std::string names[] = {"neg", "not", "ref", "deref"};
                        return zephyr::format("{} v{}", names[static_cast<usize>(value.op)],
                                              value.operand);
                    },
                    [&](const MirNewArray& value) {
                        std::string result = "array";
                        for (const usize element : value.elements) {
                            result += zephyr::format(" v{}", element);
                        }
                        return result;
                    },
                    [&](const MirIndex& value) {
                        return zephyr::format("index v{} v{}", value.object, value.index);
                    },
                    [&](const MirSetIndex& value) {
                        return zephyr::format("set_index v{} v{} v{}", value.object, value.index,
                                              value.value);
                    },
                },
                instruction.op);
            output += zephyr::format("  v{}: {}\n", instruction.result, op);
        }
    }
    return output;
}

std::string dump_lir(const LirModule& module) {
    std::string output;
    for (const LirFunction& function : module.functions) {
        output += zephyr::format("lir fn {} (slots: {})\n", function.name, function.slot_count);
        for (usize index = 0; index < function.instructions.size(); ++index) {
            const LirInstr& instruction = function.instructions[index];
            std::string details;
            switch (instruction.op) {
            case LirOp::Push: details = zephyr::format("push {}", instruction.immediate); break;
            case LirOp::PushFloat: details = zephyr::format("push_float {}", instruction.floating); break;
            case LirOp::PushStr: details = zephyr::format("str \"{}\"", instruction.text); break;
            case LirOp::Load: details = zephyr::format("load s{}", instruction.slot); break;
            case LirOp::Store: details = zephyr::format("store s{}", instruction.slot); break;
            case LirOp::Call: details = zephyr::format("call {}", instruction.text); break;
            case LirOp::Jump: details = zephyr::format("jump {}", instruction.target); break;
            case LirOp::JumpIfFalse: details = zephyr::format("jz {}", instruction.target); break;
            case LirOp::MakeClosure:
                details = zephyr::format("make_closure L{} base={} captured={}", instruction.target,
                                         instruction.slot, instruction.argc);
                break;
            case LirOp::CallClosure:
                details = zephyr::format("call_closure argc={}", instruction.argc);
                break;
            case LirOp::LoadCell:
                details = zephyr::format("load_cell s{}", instruction.slot);
                break;
            case LirOp::StoreCell:
                details = zephyr::format("store_cell s{}", instruction.slot);
                break;
            case LirOp::NewStruct:
                details = zephyr::format("new_struct {} argc={}", instruction.text, instruction.argc);
                break;
            case LirOp::NewVariant:
                details = zephyr::format("new_variant {} argc={}", instruction.text, instruction.argc);
                break;
            case LirOp::GetField:
                details = zephyr::format("get_field {}", instruction.text);
                break;
            case LirOp::Return: details = "return"; break;
            case LirOp::Print: details = "print"; break;
            default: details = "op"; break;
            }
            output += zephyr::format("  {}: {}\n", index, details);
        }
    }
    return output;
}

} // namespace zephyr::ir
