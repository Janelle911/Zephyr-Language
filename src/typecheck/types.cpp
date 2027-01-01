// ============================================================================
// File: src/typecheck/types.cpp
// Purpose: Type comparison and rendering
// ============================================================================

#include "types.hpp"

namespace zephyr::typecheck {

bool same_type(const Type& lhs, const Type& rhs) {
    if (lhs.kind != rhs.kind) {
        return false;
    }
    if (lhs.kind == TypeKind::Variable) {
        return lhs.variable == rhs.variable;
    }
    if (lhs.kind == TypeKind::Named && lhs.name != rhs.name) {
        return false;
    }
    if (lhs.args.size() != rhs.args.size()) {
        return false;
    }
    for (usize index = 0; index < lhs.args.size(); ++index) {
        if (!same_type(lhs.args[index], rhs.args[index])) {
            return false;
        }
    }
    return true;
}

std::string type_name(const Type& type) {
    switch (type.kind) {
    case TypeKind::Error: return "<error>";
    case TypeKind::Unit: return "unit";
    case TypeKind::I32: return "i32";
    case TypeKind::I64: return "i64";
    case TypeKind::F64: return "f64";
    case TypeKind::Bool: return "bool";
    case TypeKind::String: return "string";
    case TypeKind::Char: return "char";
    case TypeKind::Variable: return "T" + std::to_string(type.variable);
    case TypeKind::Named: {
        std::string result = type.name;
        if (!type.args.empty()) {
            result += '<';
            for (usize index = 0; index < type.args.size(); ++index) {
                if (index != 0U) {
                    result += ", ";
                }
                result += type_name(type.args[index]);
            }
            result += '>';
        }
        return result;
    }
    case TypeKind::Array:
        return type.args.empty() ? "[?]" : "[" + type_name(type.args[0]) + "]";
    case TypeKind::Tuple: {
        std::string result = "(";
        for (usize index = 0; index < type.args.size(); ++index) {
            if (index != 0U) {
                result += ", ";
            }
            result += type_name(type.args[index]);
        }
        return result + ")";
    }
    case TypeKind::Function: {
        std::string result = "fn(";
        for (usize index = 0; index + 1U < type.args.size(); ++index) {
            if (index != 0U) {
                result += ", ";
            }
            result += type_name(type.args[index]);
        }
        result += ")";
        if (!type.args.empty()) {
            result += " -> " + type_name(type.args.back());
        }
        return result;
    }
    }
    return "<unknown>";
}

} // namespace zephyr::typecheck
