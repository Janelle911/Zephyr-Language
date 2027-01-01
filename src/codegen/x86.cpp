// ============================================================================
// File: src/codegen/x86.cpp
// Purpose: x86-64 emitter using linear-scan register allocation
// ============================================================================

#include "x86.hpp"

#include <array>
#include <bit>
#include <string>
#include <unordered_set>
#include <vector>

#include "../support/format.hpp"
#include "regalloc.hpp"

namespace zephyr::codegen {
namespace {

[[nodiscard]] std::string_view binary_instruction(ir::LirOp op) {
    switch (op) {
    case ir::LirOp::Add: return "addq";
    case ir::LirOp::Sub: return "subq";
    case ir::LirOp::Mul: return "imulq";
    case ir::LirOp::Div: return "idivq";
    case ir::LirOp::Mod: return "idivq";
    case ir::LirOp::And: return "andq";
    case ir::LirOp::Or: return "orq";
    default: return "nop";
    }
}

[[nodiscard]] std::string_view compare_instruction(ir::LirOp op) {
    switch (op) {
    case ir::LirOp::Eq: return "sete";
    case ir::LirOp::NotEq: return "setne";
    case ir::LirOp::Lt: return "setl";
    case ir::LirOp::Gt: return "setg";
    case ir::LirOp::LtEq: return "setle";
    case ir::LirOp::GtEq: return "setge";
    default: return "sete";
    }
}

[[nodiscard]] bool is_comparison(ir::LirOp op) {
    return op == ir::LirOp::Eq || op == ir::LirOp::NotEq || op == ir::LirOp::Lt ||
           op == ir::LirOp::Gt || op == ir::LirOp::LtEq || op == ir::LirOp::GtEq;
}

[[nodiscard]] bool is_binary(ir::LirOp op) {
    return op == ir::LirOp::Add || op == ir::LirOp::Sub || op == ir::LirOp::Mul ||
           op == ir::LirOp::Div || op == ir::LirOp::Mod || op == ir::LirOp::And ||
           op == ir::LirOp::Or;
}

} // namespace

std::string emit_x86(const ir::LirModule& module) {
    std::string output = "    .text\n";
    for (const ir::LirFunction& function : module.functions) {
        const Allocation allocation = linear_scan(function);
        std::unordered_set<usize> targets;
        for (const ir::LirInstr& instruction : function.instructions) {
            if (instruction.op == ir::LirOp::Jump || instruction.op == ir::LirOp::JumpIfFalse) {
                targets.insert(instruction.target);
            }
        }
        output += zephyr::format("    .globl {}\n{}:\n", function.name, function.name);
        output += "    pushq %rbp\n    movq %rsp, %rbp\n";
        const i64 frame = static_cast<i64>(function.slot_count) * 8;
        if (frame > 0) {
            output += zephyr::format("    subq ${}, %rsp\n", frame);
        }
        for (usize index = 0; index < function.instructions.size(); ++index) {
            if (targets.find(index) != targets.end()) {
                output += zephyr::format(".L{}:\n", index);
            }
            const ir::LirInstr& instruction = function.instructions[index];
            switch (instruction.op) {
            case ir::LirOp::Push:
                output += zephyr::format("    movq ${}, %rax\n    pushq %rax\n",
                                         instruction.immediate);
                break;
            case ir::LirOp::PushStr:
                output += zephyr::format("    ;; string literal: {}\n    pushq $0\n",
                                         instruction.text);
                break;
            case ir::LirOp::Load: {
                if (instruction.slot < allocation.registers.size() &&
                    !allocation.registers[instruction.slot].empty()) {
                    output += zephyr::format("    movq %{}, %rax\n    pushq %rax\n",
                                             allocation.registers[instruction.slot]);
                } else {
                    output += zephyr::format("    movq -{}(%rbp), %rax\n    pushq %rax\n",
                                             (static_cast<i64>(instruction.slot) + 1) * 8);
                }
                break;
            }
            case ir::LirOp::Store: {
                output += "    popq %rax\n";
                if (instruction.slot < allocation.registers.size() &&
                    !allocation.registers[instruction.slot].empty()) {
                    output += zephyr::format("    movq %rax, %{}\n",
                                             allocation.registers[instruction.slot]);
                } else {
                    output += zephyr::format("    movq %rax, -{}(%rbp)\n",
                                             (static_cast<i64>(instruction.slot) + 1) * 8);
                }
                break;
            }
            case ir::LirOp::Print:
            case ir::LirOp::Println:
                output += "    popq %rsi\n    call print_value\n";
                break;
            case ir::LirOp::Call: {
                static constexpr std::array<std::string_view, 6> argument_registers = {
                    "rdi", "rsi", "rdx", "rcx", "r8", "r9"};
                for (u32 argument = instruction.argc; argument > 0U; --argument) {
                    output += "    popq %rax\n";
                    if (argument - 1U < argument_registers.size()) {
                        output += zephyr::format("    movq %rax, %{}\n",
                                                 argument_registers[argument - 1U]);
                    }
                }
                output += zephyr::format("    call {}\n", instruction.text);
                output += "    pushq %rax\n";
                break;
            }
            case ir::LirOp::Jump:
                output += zephyr::format("    jmp .L{}\n", instruction.target);
                break;
            case ir::LirOp::JumpIfFalse:
                output += "    popq %rax\n    testq %rax, %rax\n";
                output += zephyr::format("    jz .L{}\n", instruction.target);
                break;
            case ir::LirOp::PushFloat:
                output += zephyr::format(
                    "    movabsq ${}, %rax\n    movq %rax, %xmm0\n"
                    "    movq %xmm0, %rax\n    pushq %rax\n",
                    static_cast<i64>(std::bit_cast<u64>(instruction.floating)));
                break;
            case ir::LirOp::FAdd:
            case ir::LirOp::FSub:
            case ir::LirOp::FMul:
            case ir::LirOp::FDiv:
            case ir::LirOp::FEq:
            case ir::LirOp::FNotEq:
            case ir::LirOp::FLt:
            case ir::LirOp::FGt:
            case ir::LirOp::FLtEq:
            case ir::LirOp::FGtEq: {
                output += "    popq %rbx\n    popq %rax\n"
                          "    movq %rax, %xmm0\n    movq %rbx, %xmm1\n";
                switch (instruction.op) {
                case ir::LirOp::FAdd: output += "    addsd %xmm1, %xmm0\n"; break;
                case ir::LirOp::FSub: output += "    subsd %xmm1, %xmm0\n"; break;
                case ir::LirOp::FMul: output += "    mulsd %xmm1, %xmm0\n"; break;
                case ir::LirOp::FDiv: output += "    divsd %xmm1, %xmm0\n"; break;
                case ir::LirOp::FEq: output += "    ucomisd %xmm1, %xmm0\n    sete %al\n"; break;
                case ir::LirOp::FNotEq: output += "    ucomisd %xmm1, %xmm0\n    setne %al\n"; break;
                case ir::LirOp::FLt: output += "    ucomisd %xmm1, %xmm0\n    setb %al\n"; break;
                case ir::LirOp::FGt: output += "    ucomisd %xmm1, %xmm0\n    seta %al\n"; break;
                case ir::LirOp::FLtEq: output += "    ucomisd %xmm1, %xmm0\n    setbe %al\n"; break;
                case ir::LirOp::FGtEq: output += "    ucomisd %xmm1, %xmm0\n    setae %al\n"; break;
                default: break;
                }
                const bool comparison = instruction.op >= ir::LirOp::FEq &&
                                        instruction.op <= ir::LirOp::FGtEq;
                output += comparison ? "    movzbq %al, %rax\n" : "    movq %xmm0, %rax\n";
                output += "    pushq %rax\n";
                break;
            }
            case ir::LirOp::Return:
                output += "    popq %rax\n    leave\n    ret\n";
                break;
            case ir::LirOp::Nop:
                output += "    nop\n";
                break;
            default:
                if (is_comparison(instruction.op)) {
                    output += "    popq %rbx\n    popq %rax\n    cmpq %rbx, %rax\n";
                    output += zephyr::format("    {} %bl\n    movzbq %bl, %rax\n    pushq %rax\n",
                                             compare_instruction(instruction.op));
                } else if (instruction.op == ir::LirOp::Mod || instruction.op == ir::LirOp::Div) {
                    output += "    popq %rbx\n    popq %rax\n    cqto\n    idivq %rbx\n";
                    if (instruction.op == ir::LirOp::Mod) {
                        output += "    movq %rdx, %rax\n";
                    }
                    output += "    pushq %rax\n";
                } else if (is_binary(instruction.op)) {
                    output += "    popq %rbx\n    popq %rax\n";
                    output += zephyr::format("    {} %rbx, %rax\n    pushq %rax\n",
                                             binary_instruction(instruction.op));
                }
                break;
            }
        }
    }
    output += R"(
    .globl print_value
print_value:
    pushq %rbp
    movq %rsp, %rbp
    subq $48, %rsp
    movq %rdi, %rax
    movl $10, %ecx
    leaq 48(%rsp), %r10
.Lprint_loop:
    decq %r10
    xorq %rdx, %rdx
    divq %rcx
    addq $48, %rdx
    movb %dl, (%r10)
    testq %rax, %rax
    jnz .Lprint_loop
    decq %r10
    movb $10, (%r10)
    movq %r10, %rsi
    leaq 48(%rsp), %rdx
    subq %r10, %rdx
    movl $1, %eax
    movl $1, %edi
    syscall
    leave
    ret
)";
    output += "    .section .note.GNU-stack,\"\",@progbits\n";
    return output;
}

} // namespace zephyr::codegen
