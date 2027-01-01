// ============================================================================
// File: src/optimize/passes.cpp
// Purpose: Built-in MIR optimization pass implementations
// ============================================================================

#include "passes.hpp"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>

#include "../support/visitor.hpp"

namespace zephyr::optimize {
namespace {

using namespace zephyr::ir;

void replace_value(MirFunction& function, usize from, usize to) {
    if (from == to) {
        return;
    }
    for (MirInstr& instruction : function.instructions) {
        std::visit(Overloaded{
                       [&](MirBinary& value) {
                           if (value.lhs == from) value.lhs = to;
                           if (value.rhs == from) value.rhs = to;
                       },
                       [&](MirCall& value) {
                           for (usize& argument : value.arguments) {
                               if (argument == from) argument = to;
                           }
                       },
                       [&](MirBranch& value) {
                           if (value.condition == from) value.condition = to;
                       },
                       [&](MirReturn& value) {
                           if (value.value == from) value.value = to;
                       },
                       [&](MirPhi& value) {
                           for (auto& [entry, predecessor] : value.incoming) {
                               (void)predecessor;
                               if (entry == from) entry = to;
                           }
                       },
                       [](auto&) {},
                   },
                   instruction.op);
    }
}

[[nodiscard]] usize fresh_value(MirFunction& function) { return function.value_count++; }

[[nodiscard]] std::unordered_map<usize, usize> definitions(const MirFunction& function) {
    std::unordered_map<usize, usize> result;
    for (usize index = 0; index < function.instructions.size(); ++index) {
        if (function.instructions[index].result != 0U) {
            result[function.instructions[index].result] = index;
        }
    }
    return result;
}

[[nodiscard]] bool is_removable(const MirOp& op) {
    return std::holds_alternative<MirConst>(op) || std::holds_alternative<MirFloat>(op) ||
           std::holds_alternative<MirStr>(op) || std::holds_alternative<MirBinary>(op) ||
           std::holds_alternative<MirPhi>(op);
}

[[nodiscard]] std::string key_of(const MirOp& op) {
    return std::visit(
        Overloaded{
            [](const MirBinary& value) {
                return std::string("bin:") + std::to_string(static_cast<int>(value.op)) + ":" +
                       std::to_string(value.lhs) + ":" + std::to_string(value.rhs);
            },
            [](const MirConst& value) { return std::string("const:") + std::to_string(value.value); },
            [](const MirStr& value) { return std::string("str:") + value.value; },
            [](const auto&) { return std::string{}; },
        },
        op);
}

[[nodiscard]] bool has_control_flow(const MirFunction& function) {
    return std::any_of(function.instructions.begin(), function.instructions.end(),
                       [](const MirInstr& instruction) {
                           return std::holds_alternative<MirLabel>(instruction.op) ||
                                  std::holds_alternative<MirJump>(instruction.op) ||
                                  std::holds_alternative<MirBranch>(instruction.op) ||
                                  std::holds_alternative<MirPhi>(instruction.op) ||
                                  std::holds_alternative<MirCall>(instruction.op);
                       });
}

} // namespace

void constant_fold(MirModule& module) {
    for (MirFunction& function : module.functions) {
        const auto defs = definitions(function);
        for (MirInstr& instruction : function.instructions) {
            auto* binary = std::get_if<MirBinary>(&instruction.op);
            if (binary == nullptr) {
                continue;
            }
            const auto left = defs.find(binary->lhs);
            const auto right = defs.find(binary->rhs);
            if (left == defs.end() || right == defs.end()) {
                continue;
            }
            const auto* lhs = std::get_if<MirConst>(&function.instructions[left->second].op);
            const auto* rhs = std::get_if<MirConst>(&function.instructions[right->second].op);
            if (lhs == nullptr || rhs == nullptr) {
                continue;
            }
            i64 value = 0;
            switch (binary->op) {
            case MirBinary::Op::Add: value = lhs->value + rhs->value; break;
            case MirBinary::Op::Sub: value = lhs->value - rhs->value; break;
            case MirBinary::Op::Mul: value = lhs->value * rhs->value; break;
            case MirBinary::Op::Div:
                value = rhs->value == 0 ? 0 : lhs->value / rhs->value;
                break;
            case MirBinary::Op::Mod:
                value = rhs->value == 0 ? 0 : lhs->value % rhs->value;
                break;
            case MirBinary::Op::Eq: value = lhs->value == rhs->value ? 1 : 0; break;
            case MirBinary::Op::NotEq: value = lhs->value != rhs->value ? 1 : 0; break;
            case MirBinary::Op::Lt: value = lhs->value < rhs->value ? 1 : 0; break;
            case MirBinary::Op::Gt: value = lhs->value > rhs->value ? 1 : 0; break;
            case MirBinary::Op::LtEq: value = lhs->value <= rhs->value ? 1 : 0; break;
            case MirBinary::Op::GtEq: value = lhs->value >= rhs->value ? 1 : 0; break;
            case MirBinary::Op::And: value = lhs->value && rhs->value ? 1 : 0; break;
            case MirBinary::Op::Or: value = lhs->value || rhs->value ? 1 : 0; break;
            }
            const usize old_result = instruction.result;
            const usize new_result = fresh_value(function);
            instruction.result = new_result;
            instruction.op = MirConst{value};
            replace_value(function, old_result, new_result);
        }
    }
}

void dead_code_elimination(MirModule& module) {
    for (MirFunction& function : module.functions) {
        bool changed = true;
        while (changed) {
            changed = false;
            std::unordered_set<usize> used;
            for (const MirInstr& instruction : function.instructions) {
                std::visit(Overloaded{
                               [&](const MirBinary& value) {
                                   used.insert(value.lhs);
                                   used.insert(value.rhs);
                               },
                               [&](const MirCall& value) {
                                   for (const usize argument : value.arguments) {
                                       used.insert(argument);
                                   }
                               },
                               [&](const MirBranch& value) { used.insert(value.condition); },
                               [&](const MirReturn& value) { used.insert(value.value); },
                               [&](const MirPhi& value) {
                                   for (const auto& [entry, predecessor] : value.incoming) {
                                       (void)predecessor;
                                       used.insert(entry);
                                   }
                               },
                               [](const auto&) {},
                           },
                           instruction.op);
            }
            for (auto it = function.instructions.begin(); it != function.instructions.end();) {
                if (it->result != 0U && used.find(it->result) == used.end() && is_removable(it->op)) {
                    it = function.instructions.erase(it);
                    changed = true;
                } else {
                    ++it;
                }
            }
        }
        for (usize index = 0; index < function.instructions.size(); ++index) {
            const bool terminates =
                std::holds_alternative<MirReturn>(function.instructions[index].op) ||
                std::holds_alternative<MirJump>(function.instructions[index].op);
            if (!terminates) {
                continue;
            }
            auto cursor = function.instructions.begin() + static_cast<std::vector<MirInstr>::difference_type>(index + 1U);
            while (cursor != function.instructions.end() &&
                   !std::holds_alternative<MirLabel>(cursor->op)) {
                cursor = function.instructions.erase(cursor);
            }
        }
    }
}

void common_subexpression_elimination(MirModule& module) {
    for (MirFunction& function : module.functions) {
        std::unordered_map<std::string, usize> seen;
        std::unordered_set<usize> redundant;
        for (usize index = 0; index < function.instructions.size(); ++index) {
            MirInstr& instruction = function.instructions[index];
            if (std::holds_alternative<MirLabel>(instruction.op) ||
                std::holds_alternative<MirJump>(instruction.op) ||
                std::holds_alternative<MirBranch>(instruction.op)) {
                seen.clear();
                continue;
            }
            const std::string key = key_of(instruction.op);
            if (key.empty() || instruction.result == 0U) {
                continue;
            }
            const auto found = seen.find(key);
            if (found != seen.end()) {
                replace_value(function, instruction.result, found->second);
                redundant.insert(index);
            } else {
                seen[key] = instruction.result;
            }
        }
        for (auto it = function.instructions.begin(); it != function.instructions.end();) {
            const usize index = static_cast<usize>(it - function.instructions.begin());
            if (redundant.find(index) != redundant.end()) {
                it = function.instructions.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void inline_small_functions(MirModule& module) {
    std::unordered_map<std::string, const MirFunction*> available;
    for (const MirFunction& function : module.functions) {
        available[function.name] = &function;
    }
    for (MirFunction& caller : module.functions) {
        bool changed = true;
        while (changed) {
            changed = false;
            for (usize index = 0; index < caller.instructions.size(); ++index) {
                auto* call = std::get_if<MirCall>(&caller.instructions[index].op);
                if (call == nullptr) {
                    continue;
                }
                const auto found = available.find(call->name);
                if (found == available.end() || found->second == nullptr ||
                    found->second->name == caller.name || has_control_flow(*found->second) ||
                    found->second->instructions.size() > 12U) {
                    continue;
                }
                const MirFunction& callee = *found->second;
                const usize offset = caller.value_count;
                caller.value_count += callee.value_count + 1U;
                const usize call_result = caller.instructions[index].result;
                usize return_value = 0;
                std::vector<MirInstr> inserted;
                for (const MirInstr& source : callee.instructions) {
                    if (const auto* ret = std::get_if<MirReturn>(&source.op)) {
                        return_value = ret->value < callee.parameters.size() &&
                                               ret->value < call->arguments.size()
                                           ? call->arguments[ret->value]
                                           : offset + ret->value;
                        continue;
                    }
                    MirInstr clone = source;
                    if (clone.result != 0U) {
                        clone.result += offset;
                    }
                    std::visit(Overloaded{
                                   [&](MirBinary& value) {
                                       const auto map = [&](usize id) {
                                           return id < callee.parameters.size() &&
                                                          id < call->arguments.size()
                                                      ? call->arguments[id]
                                                      : id + offset;
                                       };
                                       value.lhs = map(value.lhs);
                                       value.rhs = map(value.rhs);
                                   },
                                   [&](MirReturn& value) { value.value += offset; },
                                   [](auto&) {},
                               },
                               clone.op);
                    inserted.push_back(std::move(clone));
                }
                caller.instructions.erase(caller.instructions.begin() +
                                          static_cast<std::vector<MirInstr>::difference_type>(index));
                caller.instructions.insert(caller.instructions.begin() +
                                               static_cast<std::vector<MirInstr>::difference_type>(index),
                                           inserted.begin(), inserted.end());
                replace_value(caller, call_result, return_value);
                changed = true;
                break;
            }
        }
    }
}

void loop_invariant_code_motion(MirModule& module) {
    for (MirFunction& function : module.functions) {
        std::unordered_map<usize, usize> labels;
        for (usize index = 0; index < function.instructions.size(); ++index) {
            if (const auto* label = std::get_if<MirLabel>(&function.instructions[index].op)) {
                labels[label->label] = index;
            }
        }
        std::vector<std::pair<usize, usize>> regions;
        for (usize index = 0; index < function.instructions.size(); ++index) {
            const auto* jump = std::get_if<MirJump>(&function.instructions[index].op);
            if (jump == nullptr) {
                continue;
            }
            const auto header = labels.find(jump->label);
            if (header != labels.end() && header->second < index) {
                regions.emplace_back(header->second, index);
            }
        }
        for (const auto& [begin, end] : regions) {
            const auto defs = definitions(function);
            std::vector<usize> candidates;
            for (usize index = begin + 1U; index < end; ++index) {
                const auto* binary = std::get_if<MirBinary>(&function.instructions[index].op);
                if (binary == nullptr) {
                    continue;
                }
                const auto lhs = defs.find(binary->lhs);
                const auto rhs = defs.find(binary->rhs);
                const bool left_invariant = lhs == defs.end() || lhs->second < begin;
                const bool right_invariant = rhs == defs.end() || rhs->second < begin;
                if (left_invariant && right_invariant) {
                    candidates.push_back(index);
                }
            }
            std::vector<MirInstr> rebuilt;
            std::unordered_set<usize> candidate_set{candidates.begin(), candidates.end()};
            bool hoisted = false;
            for (usize index = 0; index < function.instructions.size(); ++index) {
                if (index == begin) {
                    rebuilt.push_back(function.instructions[index]);
                    for (const usize candidate : candidates) {
                        rebuilt.push_back(function.instructions[candidate]);
                    }
                    hoisted = true;
                    continue;
                }
                if (candidate_set.find(index) != candidate_set.end()) {
                    continue;
                }
                rebuilt.push_back(function.instructions[index]);
            }
            if (hoisted) {
                function.instructions = std::move(rebuilt);
            }
        }
    }
}

void cell_promotion(MirModule& module) {
    for (MirFunction& function : module.functions) {
        const auto defs = definitions(function);
        std::unordered_set<usize> cells;
        for (const MirInstr& instruction : function.instructions) {
            if (std::holds_alternative<MirAlloc>(instruction.op)) {
                cells.insert(instruction.result);
            }
        }
        for (const usize cell : cells) {
            const MirInstr* store = nullptr;
            usize stored_value = 0;
            bool escaped = false;
            usize store_index = 0;
            for (usize index = 0; index < function.instructions.size(); ++index) {
                const MirInstr& instruction = function.instructions[index];
                if (const auto* cell_store = std::get_if<MirStoreCell>(&instruction.op)) {
                    if (cell_store->cell == cell) {
                        if (store != nullptr) {
                            escaped = true;
                        }
                        store = &instruction;
                        stored_value = cell_store->value;
                        store_index = index;
                        continue;
                    }
                }
                std::visit(Overloaded{
                               [&](const MirLoadCell& value) {
                                   (void)value;
                               },
                               [&](const MirCall& value) {
                                   for (const usize argument : value.arguments) {
                                       if (argument == cell) {
                                           escaped = true;
                                       }
                                   }
                               },
                               [&](const MirReturn& value) {
                                   if (value.value == cell) {
                                       escaped = true;
                                   }
                               },
                               [&](const MirPhi& value) {
                                   for (const auto& [entry, predecessor] : value.incoming) {
                                       (void)predecessor;
                                       if (entry == cell) {
                                           escaped = true;
                                       }
                                   }
                               },
                               [](const auto&) {},
                           },
                           instruction.op);
            }
            if (store == nullptr || escaped) {
                continue;
            }
            bool loads_after_store = true;
            for (const MirInstr& instruction : function.instructions) {
                if (const auto* load = std::get_if<MirLoadCell>(&instruction.op)) {
                    if (load->cell == cell) {
                        const auto position = defs.find(instruction.result);
                        if (position != defs.end() && position->second < store_index) {
                            loads_after_store = false;
                        }
                    }
                }
            }
            if (!loads_after_store) {
                continue;
            }
            std::vector<usize> load_results;
            for (const MirInstr& instruction : function.instructions) {
                if (const auto* load = std::get_if<MirLoadCell>(&instruction.op)) {
                    if (load->cell == cell) {
                        load_results.push_back(instruction.result);
                    }
                }
            }
            for (const usize result : load_results) {
                replace_value(function, result, stored_value);
            }
            std::vector<MirInstr> rebuilt;
            for (const MirInstr& instruction : function.instructions) {
                if (const auto* alloc = std::get_if<MirAlloc>(&instruction.op)) {
                    (void)alloc;
                    if (instruction.result == cell) {
                        continue;
                    }
                }
                if (const auto* cell_store = std::get_if<MirStoreCell>(&instruction.op)) {
                    if (cell_store->cell == cell) {
                        continue;
                    }
                }
                if (const auto* load = std::get_if<MirLoadCell>(&instruction.op)) {
                    if (load->cell == cell) {
                        continue;
                    }
                }
                rebuilt.push_back(instruction);
            }
            function.instructions = std::move(rebuilt);
            break;
        }
    }
}

} // namespace zephyr::optimize
