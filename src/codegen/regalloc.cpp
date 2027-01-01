// ============================================================================
// File: src/codegen/regalloc.cpp
// Purpose: Linear-scan register allocator implementation
// ============================================================================

#include "regalloc.hpp"

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace zephyr::codegen {
namespace {

constexpr std::array<std::string_view, 8> usable_registers = {
    "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11"};

struct Interval {
    usize first = 0;
    usize last = 0;
};

[[nodiscard]] bool touches_slot(const ir::LirInstr& instruction) {
    return instruction.op == ir::LirOp::Load || instruction.op == ir::LirOp::Store;
}

} // namespace

Allocation linear_scan(const ir::LirFunction& function) {
    const usize count = function.slot_count;
    Allocation allocation;
    allocation.registers.assign(count, "");
    if (count == 0U) {
        return allocation;
    }

    constexpr usize maximum = std::numeric_limits<usize>::max();
    std::vector<Interval> intervals(count, Interval{maximum, 0U});
    for (usize index = 0; index < function.instructions.size(); ++index) {
        const ir::LirInstr& instruction = function.instructions[index];
        if (!touches_slot(instruction)) {
            continue;
        }
        const usize slot = instruction.slot;
        if (slot >= count) {
            continue;
        }
        intervals[slot].first = std::min(intervals[slot].first, index);
        intervals[slot].last = std::max(intervals[slot].last, index);
    }

    std::vector<usize> order;
    for (usize slot = 0; slot < count; ++slot) {
        if (intervals[slot].first != maximum) {
            order.push_back(slot);
        }
    }
    std::sort(order.begin(), order.end(), [&](usize lhs, usize rhs) {
        return intervals[lhs].first < intervals[rhs].first;
    });

    std::vector<bool> occupied(usable_registers.size(), false);
    std::vector<std::pair<usize, usize>> active; // (last use, register index)
    for (const usize slot : order) {
        const usize start = intervals[slot].first;
        for (auto it = active.begin(); it != active.end();) {
            if (it->first < start) {
                occupied[it->second] = false;
                it = active.erase(it);
            } else {
                ++it;
            }
        }
        const auto free = std::find(occupied.begin(), occupied.end(), false);
        if (free == occupied.end()) {
            ++allocation.spill_count;
            continue;
        }
        const usize register_index = static_cast<usize>(free - occupied.begin());
        occupied[register_index] = true;
        allocation.registers[slot] = std::string{usable_registers[register_index]};
        active.emplace_back(intervals[slot].last, register_index);
    }
    return allocation;
}

} // namespace zephyr::codegen
