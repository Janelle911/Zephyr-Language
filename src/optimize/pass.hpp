// ============================================================================
// File: src/optimize/pass.hpp
// Purpose: Pass descriptor and dependency-resolving pass manager
// ============================================================================
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "../ir/mir.hpp"

namespace zephyr::optimize {

/// One optimization pass with explicit dependency names.
struct Pass {
    std::string name;                             ///< Unique pass name.
    std::vector<std::string> dependencies;        ///< Passes that must run first.
    std::function<void(ir::MirModule&)> transform; ///< Transformation to apply.
};

/// Runs passes in dependency order and reports applied pass names.
class PassManager {
public:
    /// Register a pass; duplicates are ignored.
    void add(Pass pass);

    /// Run all passes in topological order over the module.
    void run(ir::MirModule& module);

    /// Names in the order they were applied.
    [[nodiscard]] const std::vector<std::string>& order() const noexcept { return order_; }

private:
    std::vector<Pass> passes_;
    std::vector<std::string> order_;
};

/// Construct a default pipeline with all built-in passes.
[[nodiscard]] PassManager default_pipeline();

} // namespace zephyr::optimize
