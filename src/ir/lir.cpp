// ============================================================================
// File: src/ir/lir.cpp
// Purpose: MIR to LIR lowering with label patching and phi edge stores
// ============================================================================

#include "lir.hpp"

#include <bit>
#include <unordered_map>
#include <utility>

#include "../support/visitor.hpp"

namespace zephyr::ir {
namespace {

struct PhiEntry {
    usize value;
    usize predecessor;
    usize result;
};

class MirToLir {
public:
    explicit MirToLir(const MirFunction& source) : source_(source) {
        function_.name = source.name;
        function_.slot_count = static_cast<u32>(source.value_count);
        collect_phis();
        lower_all();
        patch_jumps();
    }

    [[nodiscard]] LirFunction take() { return std::move(function_); }

private:
    void collect_phis() {
        for (usize index = 0; index < source_.instructions.size(); ++index) {
            const auto* label = std::get_if<MirLabel>(&source_.instructions[index].op);
            if (label == nullptr) {
                continue;
            }
            std::vector<PhiEntry> entries;
            for (usize cursor = index + 1U; cursor < source_.instructions.size(); ++cursor) {
                const auto* phi = std::get_if<MirPhi>(&source_.instructions[cursor].op);
                if (phi == nullptr) {
                    break;
                }
                const usize result = source_.instructions[cursor].result;
                for (const auto& [value, predecessor] : phi->incoming) {
                    entries.push_back(PhiEntry{value, predecessor, result});
                }
            }
            if (!entries.empty()) {
                phis_[label->label] = std::move(entries);
            }
        }
    }

    void emit(LirOp op, const Span& span, usize label = 0U) {
        LirInstr instruction;
        instruction.op = op;
        instruction.label = label;
        instruction.span = span;
        function_.instructions.push_back(std::move(instruction));
    }

    void emit_push(i64 value, const Span& span) {
        LirInstr instruction;
        instruction.op = LirOp::Push;
        instruction.immediate = value;
        instruction.span = span;
        function_.instructions.push_back(std::move(instruction));
    }

    void emit_string(std::string value, const Span& span) {
        LirInstr instruction;
        instruction.op = LirOp::PushStr;
        instruction.text = std::move(value);
        instruction.span = span;
        function_.instructions.push_back(std::move(instruction));
    }

    void emit_slot(LirOp op, usize value, const Span& span) {
        LirInstr instruction;
        instruction.op = op;
        instruction.slot = static_cast<u32>(value);
        instruction.span = span;
        function_.instructions.push_back(std::move(instruction));
    }

    void emit_call(std::string name, usize argc, const Span& span) {
        LirInstr instruction;
        instruction.op = LirOp::Call;
        instruction.text = std::move(name);
        instruction.argc = static_cast<u32>(argc);
        instruction.span = span;
        function_.instructions.push_back(std::move(instruction));
    }

    void emit_phi_stores(usize target, usize predecessor, const Span& span) {
        const auto found = phis_.find(target);
        if (found == phis_.end()) {
            return;
        }
        for (const PhiEntry& entry : found->second) {
            if (entry.predecessor != predecessor) {
                continue;
            }
            emit_slot(LirOp::Load, entry.value, span);
            emit_slot(LirOp::Store, entry.result, span);
        }
    }

    [[nodiscard]] static LirOp float_binary_op(MirBinary::Op op) {
        switch (op) {
        case MirBinary::Op::Add: return LirOp::FAdd;
        case MirBinary::Op::Sub: return LirOp::FSub;
        case MirBinary::Op::Mul: return LirOp::FMul;
        case MirBinary::Op::Div: return LirOp::FDiv;
        case MirBinary::Op::Eq: return LirOp::FEq;
        case MirBinary::Op::NotEq: return LirOp::FNotEq;
        case MirBinary::Op::Lt: return LirOp::FLt;
        case MirBinary::Op::Gt: return LirOp::FGt;
        case MirBinary::Op::LtEq: return LirOp::FLtEq;
        case MirBinary::Op::GtEq: return LirOp::FGtEq;
        default: return LirOp::Nop;
        }
    }

    [[nodiscard]] static LirOp binary_op(MirBinary::Op op) {
        switch (op) {
        case MirBinary::Op::Add: return LirOp::Add;
        case MirBinary::Op::Sub: return LirOp::Sub;
        case MirBinary::Op::Mul: return LirOp::Mul;
        case MirBinary::Op::Div: return LirOp::Div;
        case MirBinary::Op::Mod: return LirOp::Mod;
        case MirBinary::Op::Eq: return LirOp::Eq;
        case MirBinary::Op::NotEq: return LirOp::NotEq;
        case MirBinary::Op::Lt: return LirOp::Lt;
        case MirBinary::Op::Gt: return LirOp::Gt;
        case MirBinary::Op::LtEq: return LirOp::LtEq;
        case MirBinary::Op::GtEq: return LirOp::GtEq;
        case MirBinary::Op::And: return LirOp::And;
        case MirBinary::Op::Or: return LirOp::Or;
        }
        return LirOp::Nop;
    }

    void lower_all() {
        for (const MirInstr& instruction : source_.instructions) {
            std::visit(
                Overloaded{
                    [&](const MirConst& value) { emit_push(value.value, instruction.span); },
                    [&](const MirFloat& value) {
                        LirInstr created;
                        created.op = LirOp::PushFloat;
                        created.floating = value.value;
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirStr& value) { emit_string(value.value, instruction.span); },
                    [&](const MirBinary& binary) {
                        emit_slot(LirOp::Load, binary.lhs, instruction.span);
                        emit_slot(LirOp::Load, binary.rhs, instruction.span);
                        emit(binary.is_float ? float_binary_op(binary.op) : binary_op(binary.op),
                             instruction.span);
                    },
                    [&](const MirCast& cast) {
                        emit_slot(LirOp::Load, cast.operand, instruction.span);
                        emit(cast.to_float ? LirOp::IntToFloat : LirOp::FloatToInt,
                             instruction.span);
                    },
                    [&](const MirDispatch& call) {
                        for (const usize argument : call.arguments) {
                            emit_slot(LirOp::Load, argument, instruction.span);
                        }
                        LirInstr created;
                        created.op = LirOp::DispatchCall;
                        created.text = call.name;
                        created.argc = static_cast<u32>(call.arguments.size());
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirCall& call) {
                        for (const usize argument : call.arguments) {
                            emit_slot(LirOp::Load, argument, instruction.span);
                        }
                        if (call.name == "print" || call.name == "println") {
                            emit(call.name == "println" ? LirOp::Println : LirOp::Print,
                                 instruction.span);
                            emit_push(0, instruction.span);
                        } else {
                            emit_call(call.name, call.arguments.size(), instruction.span);
                        }
                    },
                    [&](const MirClosureEntry&) { emit(LirOp::Nop, instruction.span); },
                    [&](const MirMakeClosure& closure) {
                        for (const usize captured : closure.captured) {
                            emit_slot(LirOp::Load, captured, instruction.span);
                        }
                        LirInstr created;
                        created.op = LirOp::MakeClosure;
                        created.slot = static_cast<u32>(closure.slot_base);
                        created.argc = static_cast<u32>(closure.captured.size());
                        created.label = closure.entry_label;
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirCallClosure& call) {
                        for (const usize argument : call.arguments) {
                            emit_slot(LirOp::Load, argument, instruction.span);
                        }
                        emit_slot(LirOp::Load, call.callee, instruction.span);
                        LirInstr created;
                        created.op = LirOp::CallClosure;
                        created.argc = static_cast<u32>(call.arguments.size());
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirStruct& structure) {
                        std::vector<std::string> names;
                        for (const auto& [name, value] : structure.fields) {
                            names.push_back(name);
                            emit_slot(LirOp::Load, value, instruction.span);
                        }
                        LirInstr created;
                        created.op = LirOp::NewStruct;
                        created.text = structure.parent.empty()
                                           ? structure.name
                                           : structure.name + "|" + structure.parent;
                        created.argc = static_cast<u32>(names.size());
                        created.field_names = std::move(names);
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirVariant& variant) {
                        for (const usize argument : variant.arguments) {
                            emit_slot(LirOp::Load, argument, instruction.span);
                        }
                        LirInstr created;
                        created.op = LirOp::NewVariant;
                        created.text = variant.name;
                        created.argc = static_cast<u32>(variant.arguments.size());
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirField& field) {
                        emit_slot(LirOp::Load, field.object, instruction.span);
                        LirInstr created;
                        created.op = LirOp::GetField;
                        created.text = field.field;
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirUnary& unary) {
                        emit_slot(LirOp::Load, unary.operand, instruction.span);
                        switch (unary.op) {
                        case MirUnary::Op::Neg: emit(LirOp::Neg, instruction.span); break;
                        case MirUnary::Op::Not: emit(LirOp::Not, instruction.span); break;
                        case MirUnary::Op::Ref: emit(LirOp::MakeRef, instruction.span); break;
                        case MirUnary::Op::Deref: emit(LirOp::Deref, instruction.span); break;
                        }
                    },
                    [&](const MirNewArray& array) {
                        for (const usize element : array.elements) {
                            emit_slot(LirOp::Load, element, instruction.span);
                        }
                        LirInstr created;
                        created.op = LirOp::NewArray;
                        created.argc = static_cast<u32>(array.elements.size());
                        created.span = instruction.span;
                        function_.instructions.push_back(std::move(created));
                    },
                    [&](const MirIndex& index) {
                        emit_slot(LirOp::Load, index.object, instruction.span);
                        emit_slot(LirOp::Load, index.index, instruction.span);
                        emit(LirOp::Index, instruction.span);
                    },
                    [&](const MirSetIndex& assignment) {
                        emit_slot(LirOp::Load, assignment.object, instruction.span);
                        emit_slot(LirOp::Load, assignment.index, instruction.span);
                        emit_slot(LirOp::Load, assignment.value, instruction.span);
                        emit(LirOp::SetIndex, instruction.span);
                        emit_slot(LirOp::Store, assignment.object, instruction.span);
                    },
                    [&](const MirAlloc&) { emit(LirOp::Alloc, instruction.span); },
                    [&](const MirLoadCell& cell) {
                        emit_slot(LirOp::Load, cell.cell, instruction.span);
                        emit(LirOp::LoadCell, instruction.span);
                    },
                    [&](const MirStoreCell& cell) {
                        emit_slot(LirOp::Load, cell.cell, instruction.span);
                        emit_slot(LirOp::Load, cell.value, instruction.span);
                        emit(LirOp::StoreCell, instruction.span);
                    },
                    [&](const MirPhi&) {},
                    [&](const MirJump& jump) {
                        emit_phi_stores(jump.label, current_label_, instruction.span);
                        emit(LirOp::Jump, instruction.span, jump.label);
                    },
                    [&](const MirBranch& branch) {
                        emit_slot(LirOp::Load, branch.condition, instruction.span);
                        emit(LirOp::JumpIfFalse, instruction.span, branch.else_label);
                    },
                    [&](const MirReturn& value) {
                        emit_slot(LirOp::Load, value.value, instruction.span);
                        emit(LirOp::Return, instruction.span);
                    },
                    [&](const MirLabel& label) {
                        label_index_[label.label] = function_.instructions.size();
                        current_label_ = label.label;
                        LirInstr marker;
                        marker.op = LirOp::Nop;
                        marker.text = "$label";
                        marker.label = label.label;
                        marker.span = instruction.span;
                        function_.instructions.push_back(std::move(marker));
                    },
                },
                instruction.op);
            if (instruction.result != 0U && !std::holds_alternative<MirPhi>(instruction.op) &&
                !std::holds_alternative<MirConst>(instruction.op) &&
                !std::holds_alternative<MirFloat>(instruction.op) &&
                !std::holds_alternative<MirStr>(instruction.op) &&
                !std::holds_alternative<MirCall>(instruction.op)) {
                emit_slot(LirOp::Store, instruction.result, instruction.span);
            }
            if (std::holds_alternative<MirConst>(instruction.op) ||
                std::holds_alternative<MirFloat>(instruction.op) ||
                std::holds_alternative<MirStr>(instruction.op) ||
                std::holds_alternative<MirCall>(instruction.op)) {
                if (instruction.result != 0U) {
                    emit_slot(LirOp::Store, instruction.result, instruction.span);
                }
            }
        }
    }

    void patch_jumps() {
        for (LirInstr& instruction : function_.instructions) {
            if (instruction.op == LirOp::Jump || instruction.op == LirOp::JumpIfFalse ||
                instruction.op == LirOp::MakeClosure) {
                const auto found = label_index_.find(instruction.label);
                instruction.target = found == label_index_.end() ? function_.instructions.size()
                                                                 : found->second;
            }
        }
    }

    const MirFunction& source_;
    LirFunction function_;
    std::unordered_map<usize, std::vector<PhiEntry>> phis_;
    std::unordered_map<usize, usize> label_index_;
    usize current_label_ = 0;
};

} // namespace

LirModule lower_to_lir(const MirModule& module) {
    LirModule result;
    for (const MirFunction& function : module.functions) {
        result.functions.push_back(MirToLir{function}.take());
    }
    return result;
}

} // namespace zephyr::ir
