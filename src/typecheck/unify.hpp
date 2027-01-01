// ============================================================================
// File: src/typecheck/unify.hpp
// Purpose: First-order unification with occurs check
// ============================================================================
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "../support/diagnostic.hpp"
#include "../support/result.hpp"
#include "types.hpp"

namespace zephyr::typecheck {

/// Description of a unification failure.
struct TypeError {
    std::string message;     ///< Error text.
    std::string suggestion;  ///< Optional actionable hint.
    Span span;               ///< Source location.
};

/// Substitution-based unifier.
class Unifier {
public:
    /// Allocate a fresh inference variable.
    [[nodiscard]] usize fresh();

    /// Follow substitutions until a non-variable type is reached.
    [[nodiscard]] Type resolve(const Type& type) const;

    /// Unify two types, binding inference variables as needed.
    [[nodiscard]] Result<void, TypeError> unify(const Type& lhs, const Type& rhs);

    /// Replace all resolved variables recursively.
    [[nodiscard]] Type normalize(const Type& type) const;

private:
    [[nodiscard]] bool occurs(usize variable, const Type& type) const;
    void substitute(usize variable, const Type& type);

    std::unordered_map<usize, Type> substitutions_;
    usize next_variable_ = 1;
};

} // namespace zephyr::typecheck
