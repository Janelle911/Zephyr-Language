// ============================================================================
// File: src/typecheck/infer_expr.cpp
// Purpose: Expression and statement type inference
// ============================================================================

#include "infer.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "../support/format.hpp"
#include "../support/visitor.hpp"

namespace zephyr::typecheck {
namespace {

using BinaryOp = ast::BinaryExpr::Op;

[[nodiscard]] bool is_numeric(const Type& type) {
    return type.kind == TypeKind::I32 || type.kind == TypeKind::I64 ||
           type.kind == TypeKind::F64 || type.kind == TypeKind::Variable;
}

} // namespace

Type TypeChecker::infer(const ast::Expr& expression, Env& environment) {
    Type result = std::visit(
        Overloaded{
            [&](const ast::IntLiteral&) { return i32_type(); },
            [&](const ast::FloatLiteral&) { return f64_type(); },
            [&](const ast::BoolLiteral&) { return bool_type(); },
            [&](const ast::StringLiteral&) { return string_type(); },
            [&](const ast::CharLiteral&) { return char_type(); },
            [&](const ast::Identifier& value) {
                const Type found = lookup(value.name, environment);
                if (found.kind != TypeKind::Error) {
                    return found;
                }
                const auto aliased = aliases_.find(value.name);
                if (aliased != aliases_.end()) {
                    const Type target = lookup(aliased->second, environment);
                    if (target.kind != TypeKind::Error) {
                        return target;
                    }
                    if (program_.globals.find(aliased->second) != program_.globals.end()) {
                        return program_.globals.at(aliased->second);
                    }
                }
                report(expression.span,
                       TypeError{zephyr::format("unknown identifier '{}'", value.name),
                                 suggest(value.name, environment), expression.span});
                return error_type();
            },
            [&](const ast::BinaryExpr& binary) {
                const Type left = infer(*binary.lhs, environment);
                const Type right = infer(*binary.rhs, environment);
                static constexpr std::string_view operator_names[] = {
                    "add", "sub", "mul", "div", "mod", "eq", "neq", "lt", "gt", "lteq",
                    "gteq", "and", "or", "shl", "shr", "assign", "add", "sub", "mul", "div"};
                if (left.kind == TypeKind::Named &&
                    binary.op != ast::BinaryExpr::Op::Assign &&
                    binary.op != ast::BinaryExpr::Op::AddAssign &&
                    binary.op != ast::BinaryExpr::Op::SubAssign &&
                    binary.op != ast::BinaryExpr::Op::MulAssign &&
                    binary.op != ast::BinaryExpr::Op::DivAssign) {
                    const std::string method =
                        std::string{operator_names[static_cast<usize>(binary.op)]};
                    const std::string mangled = left.name + "::" + method;
                    const auto overload = program_.globals.find(mangled);
                    if (overload != program_.globals.end()) {
                        if (overload->second.args.size() >= 2U) {
                            const auto matched = unifier_.unify(right, overload->second.args[1]);
                            if (!matched.has_value()) {
                                report(expression.span, matched.error());
                                return error_type();
                            }
                        }
                        program_.call_targets[expression.id] = "overload:" + mangled;
                        return overload->second.args.back();
                    }
                }
                const auto unified = unifier_.unify(left, right);
                if (!unified.has_value()) {
                    report(expression.span, unified.error());
                    return error_type();
                }
                const Type value = unifier_.resolve(left);
                switch (binary.op) {
                case BinaryOp::Add:
                case BinaryOp::Sub:
                case BinaryOp::Mul:
                case BinaryOp::Div:
                case BinaryOp::Mod:
                    if (!is_numeric(value)) {
                        report(expression.span,
                               TypeError{"arithmetic requires numeric operands", "", expression.span});
                        return error_type();
                    }
                    return value;
                case BinaryOp::Eq:
                case BinaryOp::NotEq:
                case BinaryOp::Lt:
                case BinaryOp::Gt:
                case BinaryOp::LtEq:
                case BinaryOp::GtEq:
                    return bool_type();
                case BinaryOp::And:
                case BinaryOp::Or: {
                    const auto boolean = unifier_.unify(value, bool_type());
                    if (!boolean.has_value()) {
                        report(expression.span, boolean.error());
                        return error_type();
                    }
                    return bool_type();
                }
                case BinaryOp::Shl:
                case BinaryOp::Shr: return i32_type();
                case BinaryOp::Assign:
                case BinaryOp::AddAssign:
                case BinaryOp::SubAssign:
                case BinaryOp::MulAssign:
                case BinaryOp::DivAssign: return unit_type();
                }
                return error_type();
            },
            [&](const ast::UnaryExpr& unary) {
                const Type operand = infer(*unary.operand, environment);
                switch (unary.op) {
                case ast::UnaryExpr::Op::Neg: return operand;
                case ast::UnaryExpr::Op::Not: return bool_type();
                case ast::UnaryExpr::Op::Ref:
                    return named_type("Ref", {operand});
                case ast::UnaryExpr::Op::Deref:
                    if (operand.kind == TypeKind::Named && operand.name == "Ref" &&
                        !operand.args.empty()) {
                        return operand.args[0];
                    }
                    return variable_type(unifier_.fresh());
                }
                return error_type();
            },
            [&](const ast::CallExpr& call) {
                return infer_call(call, expression.span, environment);
            },
            [&](const ast::FieldExpr& field) {
                const Type object = unifier_.resolve(infer(*field.object, environment));
                std::string owner = object.kind == TypeKind::Named ? object.name : "";
                while (!owner.empty()) {
                    const auto names = field_names_.find(owner);
                    const auto types = field_types_.find(owner);
                    if (names != field_names_.end() && types != field_types_.end()) {
                        const auto found = std::find(names->second.begin(), names->second.end(),
                                                     field.field);
                        if (found != names->second.end()) {
                            const usize index = static_cast<usize>(found - names->second.begin());
                            const auto visible = public_fields_.find(owner);
                            const bool is_public =
                                visible != public_fields_.end() &&
                                std::find(visible->second.begin(), visible->second.end(),
                                          field.field) != visible->second.end();
                            if (!is_public && current_self_type_ != object.name &&
                                current_self_type_ != owner) {
                                report(expression.span,
                                       TypeError{zephyr::format("field '{}' of {} is private",
                                                                field.field, owner),
                                                 "", expression.span});
                                return error_type();
                            }
                            if (index < types->second.size()) {
                                return types->second[index];
                            }
                        }
                    }
                    const auto parent = class_parents_.find(owner);
                    if (parent == class_parents_.end()) {
                        break;
                    }
                    owner = parent->second;
                }
                if (!owner.empty() || object.kind == TypeKind::Named) {
                    report(expression.span,
                           TypeError{zephyr::format("type {} has no field '{}'",
                                                    object.name, field.field),
                                     "", expression.span});
                    return error_type();
                }
                return variable_type(unifier_.fresh());
            },
            [&](const ast::StructLiteral& literal) {
                const auto names = field_names_.find(literal.name);
                const auto types = field_types_.find(literal.name);
                if (names == field_names_.end() || types == field_types_.end()) {
                    report(expression.span,
                           TypeError{zephyr::format("unknown struct '{}'", literal.name),
                                     "", expression.span});
                    return error_type();
                }
                for (const auto& [field_name, value] : literal.fields) {
                    std::string owner = literal.name;
                    bool field_found = false;
                    while (true) {
                        const auto owner_names = field_names_.find(owner);
                        const auto owner_types = field_types_.find(owner);
                        if (owner_names != field_names_.end() && owner_types != field_types_.end()) {
                            const auto found = std::find(owner_names->second.begin(),
                                                         owner_names->second.end(), field_name);
                            if (found != owner_names->second.end()) {
                                const usize index = static_cast<usize>(
                                    found - owner_names->second.begin());
                                const auto matched = unifier_.unify(
                                    infer(value, environment), owner_types->second[index]);
                                if (!matched.has_value()) {
                                    report(expression.span, matched.error());
                                }
                                field_found = true;
                                break;
                            }
                        }
                        const auto parent = class_parents_.find(owner);
                        if (parent == class_parents_.end()) {
                            break;
                        }
                        owner = parent->second;
                    }
                    if (!field_found) {
                        report(expression.span,
                               TypeError{zephyr::format("struct {} has no field '{}'",
                                                        literal.name, field_name),
                                         "", expression.span});
                    }
                }
                const auto parent = class_parents_.find(literal.name);
                program_.call_targets[expression.id] =
                    "$class:" + literal.name + "|" +
                    (parent == class_parents_.end() ? "" : parent->second);
                return named_type(literal.name);
            },
            [&](const ast::VariantExpr& variant) {
                for (const ast::Expr& argument : variant.arguments) {
                    (void)infer(argument, environment);
                }
                const auto owner = variant_owner_.find(variant.name);
                if (owner == variant_owner_.end()) {
                    report(expression.span,
                           TypeError{zephyr::format("unknown variant '{}'", variant.name),
                                     "", expression.span});
                    return error_type();
                }
                return named_type(owner->second);
            },
            [&](const ast::IndexExpr& index) {
                const Type object = unifier_.resolve(infer(*index.object, environment));
                (void)infer(*index.index, environment);
                if (object.kind == TypeKind::Array && !object.args.empty()) {
                    return object.args[0];
                }
                if (object.kind == TypeKind::Tuple) {
                    if (const auto* literal = std::get_if<ast::IntLiteral>(&index.index->node)) {
                        if (literal->value < object.args.size()) {
                            return object.args[static_cast<usize>(literal->value)];
                        }
                    }
                }
                return variable_type(unifier_.fresh());
            },
            [&](const ast::BlockExpr& block) { return infer_block(block, environment); },
            [&](const ast::IfExpr& conditional) {
                const Type condition = infer(*conditional.condition, environment);
                const auto boolean = unifier_.unify(condition, bool_type());
                if (!boolean.has_value()) {
                    report(expression.span, boolean.error());
                }
                Type branch = infer_block(conditional.then_branch, environment);
                if (conditional.else_branch.has_value()) {
                    const Type alternate = infer_block(*conditional.else_branch, environment);
                    const auto matched = unifier_.unify(branch, alternate);
                    if (!matched.has_value()) {
                        report(expression.span, matched.error());
                        return error_type();
                    }
                }
                return branch;
            },
            [&](const ast::WhileExpr& loop) {
                const auto boolean = unifier_.unify(infer(*loop.condition, environment), bool_type());
                if (!boolean.has_value()) {
                    report(expression.span, boolean.error());
                }
                (void)infer_block(loop.body, environment);
                return unit_type();
            },
            [&](const ast::LoopExpr& loop) {
                (void)infer_block(loop.body, environment);
                return unit_type();
            },
            [&](const ast::RangeExpr& range) {
                const Type start = infer(*range.start, environment);
                const Type end = infer(*range.end, environment);
                const auto matched = unifier_.unify(start, end);
                if (!matched.has_value()) {
                    report(expression.span, matched.error());
                }
                return named_type("Range", {i32_type()});
            },
            [&](const ast::ForExpr& loop) {
                const Type range = unifier_.resolve(infer(*loop.range, environment));
                const bool is_range = range.kind == TypeKind::Named && range.name == "Range";
                if (!is_range && range.kind != TypeKind::Array) {
                    report(expression.span,
                           TypeError{"for loop requires a range or array",
                                     "use 0..n, 0..=n or [1, 2, 3]", expression.span});
                }
                environment.push_back({});
                environment.back()[loop.name] =
                    range.kind == TypeKind::Array && !range.args.empty() ? range.args[0]
                                                                        : i32_type();
                (void)infer_block(loop.body, environment);
                environment.pop_back();
                return unit_type();
            },
            [&](const ast::MatchExpr& match) {
                const Type scrutinee_type = unifier_.resolve(infer(*match.scrutinee, environment));
                Type arm_type = variable_type(unifier_.fresh());
                bool first = true;
                bool has_catch_all = false;
                bool has_true = false;
                bool has_false = false;
                std::vector<std::string> covered_variants;
                for (const ast::MatchArm& arm : match.arms) {
                    const auto* variant = std::get_if<ast::VariantPattern>(&arm.pattern.node);
                    if (!arm.guard.has_value()) {
                        if (std::holds_alternative<ast::WildcardPattern>(arm.pattern.node) ||
                            std::holds_alternative<ast::BindingPattern>(arm.pattern.node)) {
                            has_catch_all = true;
                        } else if (const auto* lit =
                                       std::get_if<ast::LiteralPattern>(&arm.pattern.node)) {
                            if (lit->value == 1U) {
                                has_true = true;
                            } else if (lit->value == 0U) {
                                has_false = true;
                            }
                        } else if (variant != nullptr) {
                            covered_variants.push_back(variant->name);
                        }
                    }
                    if (variant != nullptr) {
                        environment.push_back({});
                        for (const std::string& binding : variant->bindings) {
                            environment.back()[binding] = variable_type(unifier_.fresh());
                        }
                    }
                    if (arm.guard.has_value()) {
                        const Type guard = infer(*arm.guard, environment);
                        const auto boolean = unifier_.unify(guard, bool_type());
                        if (!boolean.has_value()) {
                            report(arm.body.span, boolean.error());
                        }
                    }
                    const Type value = infer(arm.body, environment);
                    if (variant != nullptr) {
                        environment.pop_back();
                    }
                    if (first) {
                        arm_type = value;
                        first = false;
                    } else {
                        const auto matched = unifier_.unify(arm_type, value);
                        if (!matched.has_value()) {
                            report(arm.body.span, matched.error());
                        }
                    }
                }
                if (!has_catch_all) {
                    if (scrutinee_type.kind == TypeKind::Bool && (!has_true || !has_false)) {
                        report(expression.span,
                               TypeError{"non-exhaustive match on bool",
                                         "add missing true/false arm or '_'", expression.span});
                    } else if (scrutinee_type.kind == TypeKind::Named) {
                        std::string missing;
                        for (const auto& [var_name, owner_name] : variant_owner_) {
                            if (owner_name != scrutinee_type.name) {
                                continue;
                            }
                            if (std::find(covered_variants.begin(), covered_variants.end(),
                                          var_name) == covered_variants.end()) {
                                if (!missing.empty()) {
                                    missing += ", ";
                                }
                                missing += var_name;
                            }
                        }
                        if (!missing.empty()) {
                            report(expression.span,
                                   TypeError{zephyr::format(
                                                 "non-exhaustive match on '{}': missing {}",
                                                 scrutinee_type.name, missing),
                                             "add missing variant arm(s) or '_'", expression.span});
                        }
                    }
                }
                return arm_type;
            },
            [&](const ast::ClosureExpr& closure) {
                std::vector<Type> parameters;
                environment.push_back({});
                for (const std::string& parameter : closure.parameters) {
                    const Type parameter_type = variable_type(unifier_.fresh());
                    environment.back()[parameter] = parameter_type;
                    parameters.push_back(parameter_type);
                }
                const Type body = infer(*closure.body, environment);
                environment.pop_back();
                parameters.push_back(body);
                return function_type(std::move(parameters));
            },
            [&](const ast::AwaitExpr& awaited) {
                const Type operand = unifier_.resolve(infer(*awaited.operand, environment));
                if (operand.kind == TypeKind::Named && operand.name == "Future" &&
                    !operand.args.empty()) {
                    return operand.args[0];
                }
                return operand;
            },
            [&](const ast::CastExpr& cast) { return type_from_name(cast.target_type); },
            [&](const ast::ArrayExpr& array) {
                Type element = variable_type(unifier_.fresh());
                bool first = true;
                for (const ast::Expr& item : array.elements) {
                    const Type value = infer(item, environment);
                    if (first) {
                        element = value;
                        first = false;
                    } else {
                        const auto matched = unifier_.unify(element, value);
                        if (!matched.has_value()) {
                            report(expression.span, matched.error());
                        }
                    }
                }
                return array_type(element);
            },
            [&](const ast::TupleExpr& tuple) {
                std::vector<Type> elements;
                for (const ast::Expr& item : tuple.elements) {
                    elements.push_back(infer(item, environment));
                }
                return tuple_type(std::move(elements));
            },
            [&](const ast::PathExpr& path) {
                if (path.segments.size() >= 2U) {
                    const std::string mangled = path.segments[0] + "::" + path.segments.back();
                    const auto constant = constant_exprs_.find(mangled);
                    if (constant != constant_exprs_.end()) {
                        program_.call_targets[expression.id] = "$const:" + mangled;
                        return infer(*constant->second, environment);
                    }
                }
                return named_type(path.segments.empty() ? "" : path.segments.back());
            },
        },
        expression.node);
    record(expression, result);
    return result;
}

} // namespace zephyr::typecheck

