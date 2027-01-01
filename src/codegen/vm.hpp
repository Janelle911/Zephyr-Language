// ============================================================================
// File: src/codegen/vm.hpp
// Purpose: Self-contained LIR interpreter used by `zephyr run`
// ============================================================================
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../ir/lir.hpp"

namespace zephyr::codegen {

/// Result of interpreting a module.
struct VmOutput {
    std::string text;  ///< Text produced by print instructions.
    bool ok = true;    ///< False when execution hit the step limit.
};

/// Interprets lowered LIR without spawning external processes.
class Vm {
public:
    /// Run an entry function and collect its printed output.
    [[nodiscard]] VmOutput run(const ir::LirModule& module, std::string_view entry = "main");

    /// Runtime value: integer, string, array, struct, enum variant or reference.
    struct Value;

    /// Struct or enum payload stored behind a shared pointer.
    struct Aggregate {
        std::string tag;
        std::vector<std::pair<std::string, Value>> fields;
        std::vector<Value> elements;
        std::vector<std::string> parents;
    };

    /// Runtime value with support for cells, arrays, aggregates and closures.
    struct Value {
        i64 number = 0;
        std::string text;
        bool is_text = false;
        bool is_ref = false;
        std::shared_ptr<Value> cell;          ///< Mutable cell.
        std::vector<Value> elements;          ///< Array elements.
        std::shared_ptr<Aggregate> aggregate; ///< Struct or variant payload.
        f64 real = 0.0;                       ///< Floating point value.
        bool is_float = false;                ///< True when `real` is the payload.
    };

private:
    [[nodiscard]] Value call(const std::string& name, const std::vector<Value>& arguments,
                             const ir::LirModule& module, usize& steps);

    [[nodiscard]] Value run_function(const ir::LirFunction& function, usize start,
                                     std::vector<Value> slots, const ir::LirModule& module,
                                     usize& steps);

    [[nodiscard]] const ir::LirFunction* find(const std::string& name,
                                              const ir::LirModule& module) const;

    [[nodiscard]] Value builtin(const std::string& name,
                                const std::vector<Value>& arguments);

    std::string output_;
};

} // namespace zephyr::codegen
