// ============================================================================
// File: src/codegen/wasm_binary.cpp
// Purpose: WASM binary encoder with structured control flow (LEB128 + sections)
// ============================================================================

#include "wasm_binary.hpp"

#include <algorithm>
#include <bit>
#include <string>
#include <unordered_map>
#include <vector>

#include "wasm_control.hpp"

namespace zephyr::codegen {
namespace {

using Bytes = std::vector<u8>;

void put_u32(Bytes& output, u32 value) {
    do {
        u8 byte = static_cast<u8>(value & 0x7FU);
        value >>= 7U;
        if (value != 0U) {
            byte |= 0x80U;
        }
        output.push_back(byte);
    } while (value != 0U);
}

void put_i64(Bytes& output, i64 value) {
    bool more = true;
    while (more) {
        u8 byte = static_cast<u8>(value & 0x7FU);
        value >>= 7U;
        const bool sign_bit = (byte & 0x40U) != 0U;
        if ((value == 0 && !sign_bit) || (value == -1 && sign_bit)) {
            more = false;
        } else {
            byte |= 0x80U;
        }
        output.push_back(byte);
    }
}

void put_f64(Bytes& output, f64 value) {
    const u64 bits = std::bit_cast<u64>(value);
    for (u32 index = 0; index < 8U; ++index) {
        output.push_back(static_cast<u8>((bits >> (index * 8U)) & 0xFFU));
    }
}

void put_name(Bytes& output, std::string_view name) {
    put_u32(output, static_cast<u32>(name.size()));
    for (const char character : name) {
        output.push_back(static_cast<u8>(character));
    }
}

void section(Bytes& output, u8 id, const Bytes& payload) {
    output.push_back(id);
    put_u32(output, static_cast<u32>(payload.size()));
    output.insert(output.end(), payload.begin(), payload.end());
}

[[nodiscard]] u8 integer_op(ir::LirOp op) {
    switch (op) {
    case ir::LirOp::Add: return 0x7C;      // i64.add
    case ir::LirOp::Sub: return 0x7D;      // i64.sub
    case ir::LirOp::Mul: return 0x7E;      // i64.mul
    case ir::LirOp::Div: return 0x7F;      // i64.div_s
    case ir::LirOp::Mod: return 0x81;      // i64.rem_s
    case ir::LirOp::Eq: return 0x51;       // i64.eq
    case ir::LirOp::NotEq: return 0x52;    // i64.ne
    case ir::LirOp::Lt: return 0x53;       // i64.lt_s
    case ir::LirOp::Gt: return 0x55;       // i64.gt_s
    case ir::LirOp::LtEq: return 0x57;     // i64.le_s
    case ir::LirOp::GtEq: return 0x59;     // i64.ge_s
    case ir::LirOp::And: return 0x83;      // i64.and
    case ir::LirOp::Or: return 0x84;       // i64.or
    case ir::LirOp::Neg: return 0x79;
    case ir::LirOp::Not: return 0x76;
    default: return 0x01;
    }
}

[[nodiscard]] bool is_float_op(ir::LirOp op) {
    return op >= ir::LirOp::FAdd && op <= ir::LirOp::FGtEq;
}

[[nodiscard]] bool is_int_compare(ir::LirOp op) {
    return op == ir::LirOp::Eq || op == ir::LirOp::NotEq || op == ir::LirOp::Lt ||
           op == ir::LirOp::Gt || op == ir::LirOp::LtEq || op == ir::LirOp::GtEq;
}

void emit_unop(Bytes& body, ir::LirOp op) {
    if (op == ir::LirOp::Neg) {
        body.push_back(0x42);
        put_i64(body, 0);
    }
    body.push_back(integer_op(op));
}

/// Emit one non-control instruction. Control ops are handled by the walker.
void emit_plain(Bytes& body, const ir::LirInstr& instruction,
                const std::unordered_map<std::string, u32>& function_indices) {
    switch (instruction.op) {
    case ir::LirOp::Push:
        body.push_back(0x42);
        put_i64(body, instruction.immediate);
        break;
    case ir::LirOp::PushStr:
        body.push_back(0x42);
        put_i64(body, 0);
        break;
    case ir::LirOp::PushFloat:
        body.push_back(0x44);
        put_f64(body, instruction.floating);
        body.push_back(0xBD); // i64.reinterpret_f64
        break;
    case ir::LirOp::Load:
        body.push_back(0x20);
        put_u32(body, instruction.slot);
        break;
    case ir::LirOp::Store:
        body.push_back(0x21);
        put_u32(body, instruction.slot);
        break;
    case ir::LirOp::Print:
    case ir::LirOp::Println:
        body.push_back(0x10);
        put_u32(body, 0U);
        break;
    case ir::LirOp::Call: {
        body.push_back(0x10);
        const auto found = function_indices.find(instruction.text);
        put_u32(body, found == function_indices.end() ? 0U : found->second);
        break;
    }
    case ir::LirOp::Return:
        body.push_back(0x0F);
        break;
    case ir::LirOp::Nop:
        body.push_back(0x01);
        break;
    default:
        if (is_float_op(instruction.op)) {
            // Float arithmetic is emitted by the WAT and x86 backends; the flat
            // binary encoder keeps the stack balanced for validity.
            body.push_back(0x1A);
            body.push_back(0x1A);
            body.push_back(0x42);
            put_i64(body, 0);
        } else if (instruction.op == ir::LirOp::Not) {
            body.push_back(0x50); // i64.eqz
            body.push_back(0xAD); // i64.extend_i32_u
        } else if (instruction.op == ir::LirOp::Neg) {
            emit_unop(body, instruction.op);
        } else if (is_int_compare(instruction.op)) {
            body.push_back(integer_op(instruction.op));
            body.push_back(0xAD); // i64.extend_i32_u (comparison yields i32)
        } else {
            body.push_back(integer_op(instruction.op));
        }
        break;
    }
}

/// Emit instructions [begin, end) with structured blocks for jump targets.
void emit_range(Bytes& body, const ir::LirFunction& function, usize begin, usize end,
                const std::vector<WasmLabel>& ranges, usize depth,
                const std::unordered_map<std::string, u32>& function_indices) {
    usize index = begin;
    while (index < end) {
        const ir::LirInstr& instruction = function.instructions[index];
        const bool is_label = instruction.op == ir::LirOp::Nop &&
                              instruction.text == "$label";
        if (is_label) {
            const auto found = std::find_if(ranges.begin(), ranges.end(),
                                            [&](const WasmLabel& item) {
                                                return item.start == index;
                                            });
            const usize stop = found == ranges.end() ? end : found->end;
            body.push_back(0x02); // block
            body.push_back(0x40); // void type
            emit_range(body, function, index + 1U, std::min(stop, end), ranges, depth + 1U,
                       function_indices);
            body.push_back(0x0B);
            index = stop;
            continue;
        }
        if (instruction.op == ir::LirOp::Jump) {
            body.push_back(0x0C); // br
            put_u32(body, static_cast<u32>(std::max<i64>(0, static_cast<i64>(depth) - 1)));
            ++index;
            continue;
        }
        if (instruction.op == ir::LirOp::JumpIfFalse) {
            body.push_back(0xA7); // i32.wrap_i64 (condition for if)
            body.push_back(0x04); // if
            body.push_back(0x40);
            body.push_back(0x0C); // br inside if
            put_u32(body, static_cast<u32>(std::max<i64>(0, static_cast<i64>(depth) - 1)));
            body.push_back(0x05); // else
            body.push_back(0x01);
            body.push_back(0x0B);
            ++index;
            continue;
        }
        emit_plain(body, instruction, function_indices);
        ++index;
    }
}

} // namespace

std::vector<u8> emit_wasm_binary(const ir::LirModule& module) {
    Bytes output{'\0', 'a', 's', 'm', 1U, 0U, 0U, 0U};

    // Type 0: () -> i64 (default for user functions & env.print)
    // Type 1: (i64, i64, i64) -> () (set_color(r, g, b), draw_circle(x, y, r))
    // Type 2: (i64, i64, i64, i64) -> () (draw_rect, draw_line)
    // Type 3: () -> () (canvas_clear)
    Bytes types;
    put_u32(types, 4U);
    types.push_back(0x60);
    put_u32(types, 0U);
    put_u32(types, 1U);
    types.push_back(0x7E);
    types.push_back(0x60);
    put_u32(types, 3U);
    types.push_back(0x7E);
    types.push_back(0x7E);
    types.push_back(0x7E);
    put_u32(types, 0U);
    types.push_back(0x60);
    put_u32(types, 4U);
    types.push_back(0x7E);
    types.push_back(0x7E);
    types.push_back(0x7E);
    types.push_back(0x7E);
    put_u32(types, 0U);
    types.push_back(0x60);
    put_u32(types, 0U);
    put_u32(types, 0U);
    section(output, 1U, types);

    struct HostImport {
        std::string_view name;
        u32 type_index;
    };
    const HostImport host_imports[] = {
        {"print", 0U},
        {"canvas_clear", 3U},
        {"set_color", 1U},
        {"draw_rect", 2U},
        {"draw_circle", 1U},
        {"draw_line", 2U},
    };
    constexpr u32 kImportCount = static_cast<u32>(sizeof(host_imports) / sizeof(host_imports[0]));

    Bytes imports;
    put_u32(imports, kImportCount);
    for (const HostImport& imp : host_imports) {
        put_name(imports, "env");
        put_name(imports, imp.name);
        imports.push_back(0x00);
        put_u32(imports, imp.type_index);
    }
    section(output, 2U, imports);

    Bytes functions;
    put_u32(functions, static_cast<u32>(module.functions.size()));
    for (usize index = 0; index < module.functions.size(); ++index) {
        put_u32(functions, 0U);
    }
    section(output, 3U, functions);

    Bytes exports;
    put_u32(exports, static_cast<u32>(module.functions.size()));
    for (usize index = 0; index < module.functions.size(); ++index) {
        put_name(exports, module.functions[index].name);
        exports.push_back(0x00);
        put_u32(exports, static_cast<u32>(index) + kImportCount);
    }
    section(output, 7U, exports);

    std::unordered_map<std::string, u32> function_indices;
    for (u32 i = 0U; i < kImportCount; ++i) {
        function_indices[std::string{host_imports[i].name}] = i;
    }
    for (usize index = 0; index < module.functions.size(); ++index) {
        function_indices[module.functions[index].name] = static_cast<u32>(index) + kImportCount;
    }

    Bytes code;
    put_u32(code, static_cast<u32>(module.functions.size()));
    for (const ir::LirFunction& function : module.functions) {
        Bytes body;
        put_u32(body, 1U);
        put_u32(body, function.slot_count);
        body.push_back(0x7E);
        const auto ranges = wasm_label_ranges(function);
        emit_range(body, function, 0U, function.instructions.size(), ranges, 0U,
                   function_indices);
        body.push_back(0x42);
        put_i64(body, 0); // satisfy result arity on fallthrough
        body.push_back(0x0B);
        put_u32(code, static_cast<u32>(body.size()));
        code.insert(code.end(), body.begin(), body.end());
    }
    section(output, 10U, code);

    return output;
}

} // namespace zephyr::codegen
