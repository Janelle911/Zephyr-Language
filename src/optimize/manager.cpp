// ============================================================================
// File: src/optimize/manager.cpp
// Purpose: Pass manager implementation with dependency resolution
// ============================================================================

#include "pass.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "../support/assert.hpp"
#include "passes.hpp"

namespace zephyr::optimize {

void PassManager::add(Pass pass) {
    const auto duplicate = std::find_if(
        passes_.begin(), passes_.end(),
        [&](const Pass& existing) { return existing.name == pass.name; });
    if (duplicate != passes_.end()) {
        return;
    }
    passes_.push_back(std::move(pass));
}

void PassManager::run(ir::MirModule& module) {
    enum class State : u8 { Unvisited, Visiting, Done };
    std::vector<State> states(passes_.size(), State::Unvisited);
    std::vector<usize> sorted;

    const auto find_pass = [&](const std::string& name) {
        return std::find_if(passes_.begin(), passes_.end(),
                            [&](const Pass& entry) { return entry.name == name; });
    };

    const auto visit = [&](const auto& self, usize index) -> void {
        if (states[index] == State::Done) {
            return;
        }
        if (states[index] == State::Visiting) {
            throw InternalError("cycle involving pass '" + passes_[index].name + "'");
        }
        states[index] = State::Visiting;
        for (const std::string& dependency : passes_[index].dependencies) {
            const auto found = find_pass(dependency);
            if (found == passes_.end()) {
                throw InternalError("unknown pass dependency '" + dependency + "'");
            }
            self(self, static_cast<usize>(found - passes_.begin()));
        }
        states[index] = State::Done;
        sorted.push_back(index);
    };

    for (usize index = 0; index < passes_.size(); ++index) {
        visit(visit, index);
    }

    order_.clear();
    for (const usize index : sorted) {
        order_.push_back(passes_[index].name);
        passes_[index].transform(module);
    }
}

PassManager default_pipeline() {
    PassManager manager;
    manager.add(Pass{"constant_fold", {}, constant_fold});
    manager.add(Pass{"cse", {"constant_fold"}, common_subexpression_elimination});
    manager.add(Pass{"inline", {"constant_fold"}, inline_small_functions});
    manager.add(Pass{"licm", {"cse"}, loop_invariant_code_motion});
    manager.add(Pass{"cell_promotion", {"constant_fold"}, cell_promotion});
    manager.add(Pass{"dce", {"constant_fold", "cse", "inline", "licm", "cell_promotion"},
                     dead_code_elimination});
    return manager;
}

} // namespace zephyr::optimize
