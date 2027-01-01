// ============================================================================
// File: src/typecheck/infer_call.cpp
// Purpose: Call expression type inference
// ============================================================================

#include "infer.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "../support/format.hpp"

namespace zephyr::typecheck {

Type TypeChecker::infer_call(const ast::CallExpr& call, Span span, Env& environment) {
                if (const auto* path = std::get_if<ast::PathExpr>(&call.callee->node)) {
                    if (path->segments.size() >= 2U) {
                        std::string owner = path->segments[0];
                        if (owner == "Self") {
                            owner = current_self_type_;
                        }
                        const std::string mangled = owner + "::" + path->segments.back();
                        const auto found = program_.globals.find(mangled);
                        if (found != program_.globals.end()) {
                            const usize param_count = found->second.args.empty()
                                                          ? 0U
                                                          : found->second.args.size() - 1U;
                            usize skip = 0;
                            if (param_count > call.arguments.size()) {
                                skip = param_count - call.arguments.size();
                            }
                            if (skip > 1U) {
                                skip = 0;
                            }
                            for (usize index = 0; index < call.arguments.size(); ++index) {
                                const Type argument = infer(call.arguments[index], environment);
                                if (index + skip < found->second.args.size()) {
                                    const auto matched = unifier_.unify(
                                        argument, found->second.args[index + skip]);
                                    if (!matched.has_value()) {
                                        report(span, matched.error());
                                        return error_type();
                                    }
                                }
                            }
                            program_.call_targets[call.callee->id] =
                                skip == 1U ? "$static:" + mangled : mangled;
                            return found->second.args.back();
                        }
                        const auto variant = variant_owner_.find(path->segments.back());
                        if (variant != variant_owner_.end()) {
                            for (const ast::Expr& argument : call.arguments) {
                                (void)infer(argument, environment);
                            }
                            program_.call_targets[call.callee->id] =
                                "$variant:" + variant->second + "::" + path->segments.back();
                            return named_type(variant->second);
                        }
                    }
                }
                if (const auto* field = std::get_if<ast::FieldExpr>(&call.callee->node)) {
                    const Type object = unifier_.resolve(infer(*field->object, environment));
                    if (object.kind == TypeKind::Named && object.name.starts_with("dyn ")) {
                        const std::string trait_name = object.name.substr(4U);
                        const auto trait = traits_.find(trait_name);
                        if (trait != traits_.end()) {
                            for (const ast::TraitMethod& method : trait->second->methods) {
                                if (method.name != field->field) {
                                    continue;
                                }
                                for (const ast::Expr& argument : call.arguments) {
                                    (void)infer(argument, environment);
                                }
                                program_.call_targets[call.callee->id] =
                                    "$dispatch:" + method.name + "|" + trait_name;
                                return type_from_name(method.return_type.value_or("unit"));
                            }
                        }
                        report(span,
                               TypeError{zephyr::format("trait {} has no method '{}'",
                                                        trait_name, field->field),
                                         "", span});
                        return error_type();
                    }
                    if (object.kind == TypeKind::Named) {
                        std::string owner = object.name;
                        std::string mangled = owner + "::" + field->field;
                        auto found = program_.globals.find(mangled);
                        while (found == program_.globals.end()) {
                            const auto parent = class_parents_.find(owner);
                            if (parent == class_parents_.end()) {
                                break;
                            }
                            owner = parent->second;
                            mangled = owner + "::" + field->field;
                            found = program_.globals.find(mangled);
                        }
                        if (found == program_.globals.end()) {
                            const auto implemented = trait_impls_.find(object.name);
                            if (implemented != trait_impls_.end()) {
                                for (const std::string& trait_name : implemented->second) {
                                    const std::string candidate = trait_name + "::" + field->field;
                                    const auto trait_method = program_.globals.find(candidate);
                                    if (trait_method != program_.globals.end()) {
                                        mangled = candidate;
                                        found = trait_method;
                                        break;
                                    }
                                }
                            }
                        }
                        if (found != program_.globals.end()) {
                            program_.call_targets[call.callee->id] = mangled;
                            const auto visibility = method_public_.find(mangled);
                            if (visibility != method_public_.end() && !visibility->second &&
                                current_self_type_ != object.name) {
                                report(span,
                                       TypeError{zephyr::format("method '{}' of {} is private",
                                                                field->field, object.name),
                                                 "", span});
                                return error_type();
                            }
                            std::vector<Type> arguments{object};
                            for (const ast::Expr& argument : call.arguments) {
                                arguments.push_back(infer(argument, environment));
                            }
                            for (usize index = 0; index < arguments.size() &&
                                                      index < found->second.args.size();
                                 ++index) {
                                bool inherited_receiver = false;
                                if (index == 0U && arguments[index].kind == TypeKind::Named &&
                                    found->second.args[index].kind == TypeKind::Named) {
                                    std::string cursor = arguments[index].name;
                                    while (true) {
                                        const auto ancestor = class_parents_.find(cursor);
                                        if (ancestor == class_parents_.end()) {
                                            break;
                                        }
                                        if (ancestor->second == found->second.args[index].name) {
                                            inherited_receiver = true;
                                            break;
                                        }
                                        cursor = ancestor->second;
                                    }
                                    const auto implemented = trait_impls_.find(
                                        arguments[index].name);
                                    if (implemented != trait_impls_.end()) {
                                        const auto& traits = implemented->second;
                                        inherited_receiver =
                                            inherited_receiver ||
                                            std::find(traits.begin(), traits.end(),
                                                      found->second.args[index].name) !=
                                                traits.end();
                                    }
                                }
                                if (inherited_receiver) {
                                    continue;
                                }
                                const auto matched =
                                    unifier_.unify(arguments[index], found->second.args[index]);
                                if (!matched.has_value()) {
                                    report(span, matched.error());
                                    return error_type();
                                }
                            }
                            return found->second.args.back();
                        }
                        report(span,
                               TypeError{zephyr::format("no method '{}' on {}",
                                                        field->field, object.name),
                                         "", span});
                        return error_type();
                    }
                }
                std::string called_name;
                if (const auto* identifier =
                        std::get_if<ast::Identifier>(&call.callee->node)) {
                    called_name = identifier->name;
                    const auto aliased = aliases_.find(called_name);
                    if (aliased != aliases_.end()) {
                        called_name = aliased->second;
                        program_.call_targets[call.callee->id] = called_name;
                    }
                }
                if (called_name == "print" || called_name == "println") {
                    for (const ast::Expr& argument : call.arguments) {
                        (void)infer(argument, environment);
                    }
                    return unit_type();
                }
                const Type callee = unifier_.resolve(infer(*call.callee, environment));
                std::vector<Type> arguments;
                for (const ast::Expr& argument : call.arguments) {
                    arguments.push_back(infer(argument, environment));
                }
                if (callee.kind == TypeKind::Function) {
                    const usize parameter_count = callee.args.empty() ? 0U : callee.args.size() - 1U;
                    if (arguments.size() != parameter_count) {
                        report(span,
                               TypeError{zephyr::format("expected {} arguments, found {}",
                                                        parameter_count, arguments.size()),
                                         "", span});
                        return error_type();
                    }
                    for (usize index = 0; index < arguments.size(); ++index) {
                        const auto matched = unifier_.unify(arguments[index], callee.args[index]);
                        if (!matched.has_value()) {
                            report(span, matched.error());
                            return error_type();
                        }
                    }
                    if (!called_name.empty()) {
                        const auto bounds = function_bounds_.find(called_name);
                        const auto vars = generic_vars_.find(called_name);
                        if (bounds != function_bounds_.end() && vars != generic_vars_.end()) {
                            for (const auto& [parameter, trait_name] : bounds->second) {
                                const auto variable = vars->second.find(parameter);
                                if (variable == vars->second.end()) {
                                    continue;
                                }
                                const Type concrete = unifier_.resolve(variable->second);
                                if (concrete.kind != TypeKind::Named) {
                                    continue;
                                }
                                const auto implemented = trait_impls_.find(concrete.name);
                                const bool ok = implemented != trait_impls_.end() &&
                                                std::find(implemented->second.begin(),
                                                          implemented->second.end(),
                                                          trait_name) != implemented->second.end();
                                if (!ok) {
                                    report(span,
                                           TypeError{zephyr::format("type {} does not implement {}",
                                                                    concrete.name, trait_name),
                                                     "", span});
                                }
                            }
                        }
                    }
                    return callee.args.back();
                }
                if (callee.kind == TypeKind::Variable) {
                    Type result_type = variable_type(unifier_.fresh());
                    arguments.push_back(result_type);
                    const auto matched = unifier_.unify(callee, function_type(arguments));
                    if (!matched.has_value()) {
                        report(span, matched.error());
                        return error_type();
                    }
                    return result_type;
                }
                report(span,
                       TypeError{zephyr::format("cannot call value of type {}",
                                                type_name(callee)),
                                 "", span});
                return error_type();
}

} // namespace zephyr::typecheck
