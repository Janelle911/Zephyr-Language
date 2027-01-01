// ============================================================================
// File: src/codegen/vm.cpp
// Purpose: LIR interpreter implementation
// ============================================================================

#include "vm.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "../support/format.hpp"
#include "../support/io.hpp"
#include "../support/numeric.hpp"

namespace zephyr::codegen {
namespace {

constexpr usize step_limit = 1000000U;

[[nodiscard]] i64 as_number(const Vm::Value& value) {
    if (value.is_ref && value.cell != nullptr) {
        return as_number(*value.cell);
    }
    return value.is_text ? 0 : value.number;
}

[[nodiscard]] f64 as_float(const Vm::Value& value) {
    if (value.is_ref && value.cell != nullptr) {
        return as_float(*value.cell);
    }
    return value.is_float ? value.real : static_cast<f64>(value.number);
}

} // namespace

const ir::LirFunction* Vm::find(const std::string& name, const ir::LirModule& module) const {
    for (const ir::LirFunction& function : module.functions) {
        if (function.name == name) {
            return &function;
        }
    }
    return nullptr;
}

Vm::Value Vm::call(const std::string& name, const std::vector<Value>& arguments,
                   const ir::LirModule& module, usize& steps) {
    const ir::LirFunction* function = find(name, module);
    if (function == nullptr) {
        return builtin(name, arguments);
    }
    std::vector<Value> slots(function->slot_count);
    for (usize index = 0; index < arguments.size() && index + 1U < slots.size(); ++index) {
        slots[index + 1U] = arguments[index];
    }
    return run_function(*function, 0U, std::move(slots), module, steps);
}

Vm::Value Vm::run_function(const ir::LirFunction& function, usize start, std::vector<Value> slots,
                           const ir::LirModule& module, usize& steps) {
    std::vector<Value> stack;
    usize pc = start;

    while (pc < function.instructions.size()) {
        if (++steps > step_limit) {
            return Value{};
        }
        const ir::LirInstr& instruction = function.instructions[pc];
        const auto pop = [&]() {
            Value value = stack.empty() ? Value{} : stack.back();
            if (!stack.empty()) {
                stack.pop_back();
            }
            return value;
        };
        const auto push_number = [&](i64 value) {
            stack.push_back(Value{value, "", false, false, nullptr, {}, nullptr, 0.0, false});
        };
        const auto push_float = [&](f64 value) {
            stack.push_back(Value{0, "", false, false, nullptr, {}, nullptr, value, true});
        };

        switch (instruction.op) {
        case ir::LirOp::Push:
            push_number(instruction.immediate);
            ++pc;
            break;
        case ir::LirOp::PushStr:
            stack.push_back(Value{0, instruction.text, true, false, nullptr, {}, nullptr, 0.0, false});
            ++pc;
            break;
        case ir::LirOp::Load:
            stack.push_back(instruction.slot < slots.size() ? slots[instruction.slot] : Value{});
            ++pc;
            break;
        case ir::LirOp::Store: {
            const Value value = pop();
            if (instruction.slot < slots.size()) {
                slots[instruction.slot] = value;
            }
            ++pc;
            break;
        }
        case ir::LirOp::Alloc:
            stack.push_back(Value{0, "", false, true,
                                  std::make_shared<Value>(Value{}), {}, nullptr, 0.0, false});
            ++pc;
            break;
        case ir::LirOp::LoadCell: {
            const Value reference = pop();
            stack.push_back(reference.cell != nullptr ? *reference.cell : Value{});
            ++pc;
            break;
        }
        case ir::LirOp::StoreCell: {
            const Value value = pop();
            const Value reference = pop();
            if (reference.cell != nullptr) {
                *reference.cell = value;
            }
            ++pc;
            break;
        }
        case ir::LirOp::MakeRef: {
            const Value operand = pop();
            stack.push_back(Value{0, "", false, true,
                                  std::make_shared<Value>(operand), {}, nullptr, 0.0, false});
            ++pc;
            break;
        }
        case ir::LirOp::Deref: {
            const Value reference = pop();
            stack.push_back(reference.cell != nullptr ? *reference.cell : Value{});
            ++pc;
            break;
        }
        case ir::LirOp::MakeClosure: {
            std::vector<Value> captured;
            for (u32 index = 0; index < instruction.argc; ++index) {
                captured.push_back(pop());
            }
            std::reverse(captured.begin(), captured.end());
            auto aggregate = std::make_shared<Aggregate>();
            aggregate->tag = "$closure";
            aggregate->elements = std::move(captured);
            aggregate->fields.emplace_back(
                "$base", Value{static_cast<i64>(instruction.slot), "", false, false, nullptr, {},
                               nullptr, 0.0, false});
            stack.push_back(Value{static_cast<i64>(instruction.target), "", false, false, nullptr,
                                  {}, aggregate, 0.0, false});
            ++pc;
            break;
        }
        case ir::LirOp::CallClosure: {
            const Value closure = pop();
            std::vector<Value> arguments;
            for (u32 index = 0; index < instruction.argc; ++index) {
                arguments.push_back(pop());
            }
            std::reverse(arguments.begin(), arguments.end());
            if (closure.aggregate != nullptr && closure.aggregate->tag == "$closure") {
                std::vector<Value> frame(function.slot_count);
                usize offset = 0;
                for (const auto& [name, value] : closure.aggregate->fields) {
                    if (name == "$base") {
                        offset = static_cast<usize>(as_number(value));
                    }
                }
                for (usize index = 0;
                     index < closure.aggregate->elements.size() && offset + index < frame.size();
                     ++index) {
                    frame[offset + index] = closure.aggregate->elements[index];
                }
                const usize argument_base = offset + closure.aggregate->elements.size();
                for (usize index = 0; index < arguments.size() && argument_base + index < frame.size();
                     ++index) {
                    frame[argument_base + index] = arguments[index];
                }
                stack.push_back(run_function(function, static_cast<usize>(closure.number),
                                             std::move(frame), module, steps));
            } else {
                push_number(0);
            }
            ++pc;
            break;
        }
        case ir::LirOp::NewStruct: {
            std::vector<Value> values;
            for (u32 index = 0; index < instruction.argc; ++index) {
                values.push_back(pop());
            }
            std::reverse(values.begin(), values.end());
            auto aggregate = std::make_shared<Aggregate>();
            const usize separator = instruction.text.find('|');
            aggregate->tag = separator == std::string::npos
                                 ? instruction.text
                                 : instruction.text.substr(0U, separator);
            if (separator != std::string::npos) {
                aggregate->parents.push_back(instruction.text.substr(separator + 1U));
            }
            for (u32 index = 0; index < instruction.argc && index < values.size(); ++index) {
                const std::string name = index < instruction.field_names.size()
                                             ? instruction.field_names[index]
                                             : "";
                aggregate->fields.emplace_back(name, values[index]);
            }
            stack.push_back(Value{0, "", false, false, nullptr, {}, aggregate, 0.0, false});
            ++pc;
            break;
        }
        case ir::LirOp::NewVariant: {
            std::vector<Value> values;
            for (u32 index = 0; index < instruction.argc; ++index) {
                values.push_back(pop());
            }
            std::reverse(values.begin(), values.end());
            auto aggregate = std::make_shared<Aggregate>();
            aggregate->tag = instruction.text;
            aggregate->elements = std::move(values);
            stack.push_back(Value{0, "", false, false, nullptr, {}, aggregate, 0.0, false});
            ++pc;
            break;
        }
        case ir::LirOp::GetField: {
            const Value object = pop();
            Value result;
            if (object.aggregate != nullptr && instruction.text == "$tag") {
                result = Value{0, object.aggregate->tag, true, false, nullptr, {}, nullptr, 0.0, false};
            } else if (object.aggregate != nullptr && !instruction.text.empty() &&
                       instruction.text[0] >= '0' && instruction.text[0] <= '9') {
                const usize index = static_cast<usize>(instruction.text[0] - '0');
                if (index < object.aggregate->elements.size()) {
                    result = object.aggregate->elements[index];
                }
            } else if (object.aggregate != nullptr) {
                for (const auto& [name, value] : object.aggregate->fields) {
                    if (name == instruction.text) {
                        result = value;
                        break;
                    }
                }
            }
            stack.push_back(std::move(result));
            ++pc;
            break;
        }
        case ir::LirOp::NewArray: {
            std::vector<Value> elements;
            for (u32 index = 0; index < instruction.argc; ++index) {
                elements.push_back(pop());
            }
            std::reverse(elements.begin(), elements.end());
            stack.push_back(Value{0, "", false, false, nullptr, std::move(elements), nullptr, 0.0, false});
            ++pc;
            break;
        }
        case ir::LirOp::Index: {
            const Value position = pop();
            const Value array = pop();
            const i64 index = as_number(position);
            const bool valid = index >= 0 && static_cast<usize>(index) < array.elements.size();
            stack.push_back(valid ? array.elements[static_cast<usize>(index)] : Value{});
            ++pc;
            break;
        }
        case ir::LirOp::SetIndex: {
            const Value value = pop();
            const Value position = pop();
            Value array = pop();
            const i64 index = as_number(position);
            if (index >= 0 && static_cast<usize>(index) < array.elements.size()) {
                array.elements[static_cast<usize>(index)] = value;
            }
            stack.push_back(std::move(array));
            ++pc;
            break;
        }
        case ir::LirOp::PushFloat:
            push_float(instruction.floating);
            ++pc;
            break;
        case ir::LirOp::IntToFloat:
            push_float(static_cast<f64>(as_number(pop())));
            ++pc;
            break;
        case ir::LirOp::FloatToInt:
            push_number(static_cast<i64>(as_float(pop())));
            ++pc;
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
            const Value rhs = pop();
            const Value lhs = pop();
            const f64 left = as_float(lhs);
            const f64 right = as_float(rhs);
            switch (instruction.op) {
            case ir::LirOp::FAdd: push_float(left + right); break;
            case ir::LirOp::FSub: push_float(left - right); break;
            case ir::LirOp::FMul: push_float(left * right); break;
            case ir::LirOp::FDiv: push_float(right == 0.0 ? 0.0 : left / right); break;
            case ir::LirOp::FEq: push_number(left == right ? 1 : 0); break;
            case ir::LirOp::FNotEq: push_number(left == right ? 0 : 1); break;
            case ir::LirOp::FLt: push_number(left < right ? 1 : 0); break;
            case ir::LirOp::FGt: push_number(left > right ? 1 : 0); break;
            case ir::LirOp::FLtEq: push_number(left <= right ? 1 : 0); break;
            case ir::LirOp::FGtEq: push_number(left >= right ? 1 : 0); break;
            default: break;
            }
            ++pc;
            break;
        }
        case ir::LirOp::Neg:
            push_number(-as_number(pop()));
            ++pc;
            break;
        case ir::LirOp::Not:
            push_number(as_number(pop()) == 0 ? 1 : 0);
            ++pc;
            break;
        case ir::LirOp::Add:
        case ir::LirOp::Sub:
        case ir::LirOp::Mul:
        case ir::LirOp::Div:
        case ir::LirOp::Mod:
        case ir::LirOp::Eq:
        case ir::LirOp::NotEq:
        case ir::LirOp::Lt:
        case ir::LirOp::Gt:
        case ir::LirOp::LtEq:
        case ir::LirOp::GtEq:
        case ir::LirOp::And:
        case ir::LirOp::Or: {
            const Value rhs = pop();
            const Value lhs = pop();
            const i64 left = as_number(lhs);
            const i64 right = as_number(rhs);
            i64 result = 0;
            switch (instruction.op) {
            case ir::LirOp::Add: result = left + right; break;
            case ir::LirOp::Sub: result = left - right; break;
            case ir::LirOp::Mul: result = left * right; break;
            case ir::LirOp::Div: result = right == 0 ? 0 : left / right; break;
            case ir::LirOp::Mod: result = right == 0 ? 0 : left % right; break;
            case ir::LirOp::Eq:
                result = lhs.is_text && rhs.is_text ? (lhs.text == rhs.text ? 1 : 0)
                                                    : (left == right ? 1 : 0);
                break;
            case ir::LirOp::NotEq: result = left == right ? 0 : 1; break;
            case ir::LirOp::Lt: result = left < right ? 1 : 0; break;
            case ir::LirOp::Gt: result = left > right ? 1 : 0; break;
            case ir::LirOp::LtEq: result = left <= right ? 1 : 0; break;
            case ir::LirOp::GtEq: result = left >= right ? 1 : 0; break;
            case ir::LirOp::And: result = left && right ? 1 : 0; break;
            case ir::LirOp::Or: result = left || right ? 1 : 0; break;
            default: break;
            }
            push_number(result);
            ++pc;
            break;
        }
        case ir::LirOp::DispatchCall: {
            std::vector<Value> arguments;
            for (u32 index = 0; index < instruction.argc; ++index) {
                arguments.push_back(pop());
            }
            std::reverse(arguments.begin(), arguments.end());
            const std::string encoded = instruction.text.substr(10U);
            const usize separator = encoded.find('|');
            const std::string method_name = encoded.substr(0U, separator);
            const std::string trait_name = separator == std::string::npos
                                               ? ""
                                               : encoded.substr(separator + 1U);
            std::string tag;
            if (!arguments.empty() && arguments[0].aggregate != nullptr) {
                tag = arguments[0].aggregate->tag;
            }
            std::string target = trait_name + "::" + method_name;
            if (!tag.empty() && tag != "$closure") {
                const std::string concrete = tag + "::" + method_name;
                if (find(concrete, module) != nullptr) {
                    target = concrete;
                } else if (!arguments.empty() && arguments[0].aggregate != nullptr) {
                    for (const std::string& parent : arguments[0].aggregate->parents) {
                        const std::string inherited = parent + "::" + method_name;
                        if (find(inherited, module) != nullptr) {
                            target = inherited;
                            break;
                        }
                    }
                }
            }
            stack.push_back(call(target, arguments, module, steps));
            ++pc;
            break;
        }
        case ir::LirOp::Call: {
            std::vector<Value> arguments;
            for (u32 index = 0; index < instruction.argc; ++index) {
                arguments.push_back(pop());
            }
            std::reverse(arguments.begin(), arguments.end());
            stack.push_back(call(instruction.text, arguments, module, steps));
            ++pc;
            break;
        }
        case ir::LirOp::Print:
        case ir::LirOp::Println: {
            const Value value = pop();
            if (value.is_text) {
                output_ += value.text;
            } else if (value.is_float) {
                output_ += zephyr::format("{}", value.real);
            } else {
                output_ += std::to_string(as_number(value));
            }
            if (instruction.op == ir::LirOp::Println) {
                output_ += '\n';
            }
            ++pc;
            break;
        }
        case ir::LirOp::Jump:
            pc = instruction.target;
            break;
        case ir::LirOp::JumpIfFalse:
            pc = as_number(pop()) == 0 ? instruction.target : pc + 1U;
            break;
        case ir::LirOp::Return:
            return pop();
        case ir::LirOp::Nop:
            ++pc;
            break;
        }
    }
    return Value{};
}

VmOutput Vm::run(const ir::LirModule& module, std::string_view entry) {
    output_.clear();
    usize steps = 0;
    (void)call(std::string{entry}, {}, module, steps);
    return VmOutput{output_, steps <= step_limit};
}

} // namespace zephyr::codegen
