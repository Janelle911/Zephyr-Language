// ============================================================================
// File: src/typecheck/unify.cpp
// Purpose: Unification implementation
// ============================================================================

#include "unify.hpp"

#include "../support/format.hpp"

namespace zephyr::typecheck {

usize Unifier::fresh() { return next_variable_++; }

Type Unifier::resolve(const Type& type) const {
    Type current = type;
    usize steps = 0;
    while (current.kind == TypeKind::Variable && steps < 1024U) {
        const auto found = substitutions_.find(current.variable);
        if (found == substitutions_.end()) {
            break;
        }
        current = found->second;
        ++steps;
    }
    return current;
}

bool Unifier::occurs(usize variable, const Type& type) const {
    const Type current = resolve(type);
    if (current.kind == TypeKind::Variable) {
        return current.variable == variable;
    }
    for (const Type& argument : current.args) {
        if (occurs(variable, argument)) {
            return true;
        }
    }
    return false;
}

void Unifier::substitute(usize variable, const Type& type) {
    substitutions_[variable] = type;
}

Result<void, TypeError> Unifier::unify(const Type& lhs, const Type& rhs) {
    const Type left = resolve(lhs);
    const Type right = resolve(rhs);
    if (left.kind == TypeKind::Error || right.kind == TypeKind::Error) {
        return {};
    }
    if (left.kind == TypeKind::Variable) {
        if (right.kind == TypeKind::Variable && left.variable == right.variable) {
            return {};
        }
        if (occurs(left.variable, right)) {
            return err(TypeError{"infinite type detected", "check recursive definitions", Span{}});
        }
        substitute(left.variable, right);
        return {};
    }
    if (right.kind == TypeKind::Variable) {
        if (occurs(right.variable, left)) {
            return err(TypeError{"infinite type detected", "check recursive definitions", Span{}});
        }
        substitute(right.variable, left);
        return {};
    }
    if (left.kind != right.kind) {
        return err(TypeError{
            zephyr::format("type mismatch: cannot use {} as {}", type_name(left), type_name(right)),
            "consider an explicit 'as' cast", Span{}});
    }
    if (left.kind == TypeKind::Named && left.name != right.name) {
        return err(TypeError{
            zephyr::format("type mismatch: {} is not {}", type_name(left), type_name(right)),
            "", Span{}});
    }
    if (left.args.size() != right.args.size()) {
        return err(TypeError{zephyr::format("arity mismatch between {} and {}",
                                            type_name(left), type_name(right)),
                             "", Span{}});
    }
    for (usize index = 0; index < left.args.size(); ++index) {
        const auto result = unify(left.args[index], right.args[index]);
        if (!result.has_value()) {
            return err(result.error());
        }
    }
    return {};
}

Type Unifier::normalize(const Type& type) const {
    const Type resolved = resolve(type);
    Type result = resolved;
    for (Type& argument : result.args) {
        argument = normalize(argument);
    }
    return result;
}

} // namespace zephyr::typecheck
