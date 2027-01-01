// ============================================================================
// File: src/typecheck/types.hpp
// Purpose: Type representation for Hindley-Milner style inference
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "../support/types.hpp"

namespace zephyr::typecheck {

/// Categories of Zephyr types.
enum class TypeKind : u8 {
    Error,
    Unit,
    I32,
    I64,
    F64,
    Bool,
    String,
    Char,
    Variable,
    Function,
    Array,
    Tuple,
    Named,
};

/// A type expression; Variable nodes carry an id resolved by the unifier.
struct Type {
    TypeKind kind = TypeKind::Error;
    usize variable = 0;      ///< Identity of an inference variable.
    std::string name;        ///< Named type or generic parameter name.
    std::vector<Type> args;  ///< Function params/result, element or type arguments.
};

/// The error type, used to keep inference running after a failure.
[[nodiscard]] constexpr Type error_type() noexcept { return Type{TypeKind::Error, 0U, {}, {}}; }

/// The unit type.
[[nodiscard]] constexpr Type unit_type() noexcept { return Type{TypeKind::Unit, 0U, {}, {}}; }

/// 32-bit integer type.
[[nodiscard]] constexpr Type i32_type() noexcept { return Type{TypeKind::I32, 0U, {}, {}}; }

/// 64-bit integer type.
[[nodiscard]] constexpr Type i64_type() noexcept { return Type{TypeKind::I64, 0U, {}, {}}; }

/// 64-bit floating point type.
[[nodiscard]] constexpr Type f64_type() noexcept { return Type{TypeKind::F64, 0U, {}, {}}; }

/// Boolean type.
[[nodiscard]] constexpr Type bool_type() noexcept { return Type{TypeKind::Bool, 0U, {}, {}}; }

/// String type.
[[nodiscard]] constexpr Type string_type() noexcept { return Type{TypeKind::String, 0U, {}, {}}; }

/// Character type.
[[nodiscard]] constexpr Type char_type() noexcept { return Type{TypeKind::Char, 0U, {}, {}}; }

/// Fresh inference variable.
[[nodiscard]] constexpr Type variable_type(usize id) noexcept {
    return Type{TypeKind::Variable, id, {}, {}};
}

/// Function type; the last entry of args is the return type.
[[nodiscard]] inline Type function_type(std::vector<Type> parts) {
    return Type{TypeKind::Function, 0U, {}, std::move(parts)};
}

/// Array type with one element type in args.
[[nodiscard]] inline Type array_type(Type element) {
    return Type{TypeKind::Array, 0U, {}, {std::move(element)}};
}

/// Tuple type whose args are the element types.
[[nodiscard]] inline Type tuple_type(std::vector<Type> elements) {
    return Type{TypeKind::Tuple, 0U, {}, std::move(elements)};
}

/// User-defined type with optional type arguments.
[[nodiscard]] inline Type named_type(std::string name, std::vector<Type> arguments = {}) {
    return Type{TypeKind::Named, 0U, std::move(name), std::move(arguments)};
}

/// True when both types are structurally identical.
[[nodiscard]] bool same_type(const Type& lhs, const Type& rhs);

/// Render a type for diagnostics.
[[nodiscard]] std::string type_name(const Type& type);

} // namespace zephyr::typecheck
