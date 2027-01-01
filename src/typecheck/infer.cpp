// ============================================================================
// File: src/typecheck/infer.cpp
// Purpose: Type inference implementation
// ============================================================================

#include "infer.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "../support/format.hpp"
#include "../support/visitor.hpp"

namespace zephyr::typecheck {
namespace {

[[nodiscard]] usize edit_distance(std::string_view left, std::string_view right) {
    std::vector<usize> previous(right.size() + 1U, 0U);
    std::vector<usize> current(right.size() + 1U, 0U);
    for (usize index = 0; index <= right.size(); ++index) {
        previous[index] = index;
    }
    for (usize row = 1; row <= left.size(); ++row) {
        current[0] = row;
        for (usize column = 1; column <= right.size(); ++column) {
            const usize cost = left[row - 1U] == right[column - 1U] ? 0U : 1U;
            current[column] = std::min({previous[column] + 1U, current[column - 1U] + 1U,
                                        previous[column - 1U] + cost});
        }
        std::swap(previous, current);
    }
    return previous[right.size()];
}

} // namespace

TypeChecker::TypeChecker(SourceManager& sources, FileId file, DiagnosticBag& diagnostics)
    : file_(file), diagnostics_(diagnostics) {
    (void)sources;
}

TypedProgram TypeChecker::check(const ast::Module& module) {
    program_ = TypedProgram{};
    unifier_ = Unifier{};
    field_names_.clear();
    field_types_.clear();
    public_fields_.clear();
    method_public_.clear();
    class_parents_.clear();
    aliases_.clear();
    variant_owner_.clear();
    traits_.clear();
    method_owner_.clear();
    generic_vars_.clear();
    function_bounds_.clear();
    trait_impls_.clear();
    constant_exprs_.clear();
    current_self_type_.clear();
    globals_.clear();
    globals_.push_back({});
    variant_owner_["Some"] = "Option";
    variant_owner_["None"] = "Option";
    variant_owner_["Ok"] = "Result";
    variant_owner_["Err"] = "Result";
    globals_[0]["print"] = function_type({string_type(), unit_type()});
    globals_[0]["len"] = function_type({string_type(), i32_type()});
    globals_[0]["abs"] = function_type({i32_type(), i32_type()});
    globals_[0]["min"] = function_type({i32_type(), i32_type(), i32_type()});
    globals_[0]["max"] = function_type({i32_type(), i32_type(), i32_type()});
    globals_[0]["sqrt"] = function_type({f64_type(), f64_type()});
    globals_[0]["pow"] = function_type({f64_type(), i32_type(), f64_type()});
    globals_[0]["floor"] = function_type({f64_type(), f64_type()});
    globals_[0]["ceil"] = function_type({f64_type(), f64_type()});
    globals_[0]["round"] = function_type({f64_type(), f64_type()});
    globals_[0]["to_string"] = function_type({i32_type(), string_type()});
    globals_[0]["contains"] = function_type({string_type(), string_type(), bool_type()});
    globals_[0]["starts_with"] = function_type({string_type(), string_type(), bool_type()});
    globals_[0]["ends_with"] = function_type({string_type(), string_type(), bool_type()});
    globals_[0]["upper"] = function_type({string_type(), string_type()});
    globals_[0]["lower"] = function_type({string_type(), string_type()});
    globals_[0]["trim"] = function_type({string_type(), string_type()});
    globals_[0]["concat"] = function_type({string_type(), string_type(), string_type()});
    globals_[0]["char_at"] = function_type({string_type(), i32_type(), char_type()});
    globals_[0]["i32"] = function_type({f64_type(), i32_type()});
    globals_[0]["f64"] = function_type({i32_type(), f64_type()});
    globals_[0]["bool"] = function_type({i32_type(), bool_type()});
    globals_[0]["assert"] = function_type({bool_type(), unit_type()});
    globals_[0]["canvas_clear"] = function_type({unit_type()});
    globals_[0]["set_color"] = function_type({i32_type(), i32_type(), i32_type(), unit_type()});
    globals_[0]["draw_rect"] = function_type({i32_type(), i32_type(), i32_type(), i32_type(),
                                              unit_type()});
    globals_[0]["draw_circle"] = function_type({i32_type(), i32_type(), i32_type(), unit_type()});
    globals_[0]["draw_line"] = function_type({i32_type(), i32_type(), i32_type(), i32_type(),
                                              unit_type()});
    globals_[0]["sin"] = function_type({f64_type(), f64_type()});
    globals_[0]["cos"] = function_type({f64_type(), f64_type()});
    globals_[0]["tan"] = function_type({f64_type(), f64_type()});
    globals_[0]["exp"] = function_type({f64_type(), f64_type()});
    globals_[0]["ln"] = function_type({f64_type(), f64_type()});
    globals_[0]["atan2"] = function_type({f64_type(), f64_type(), f64_type()});
    globals_[0]["clamp"] = function_type({f64_type(), f64_type(), f64_type(), f64_type()});
    globals_[0]["hypot"] = function_type({f64_type(), f64_type(), f64_type()});
    globals_[0]["fabs"] = function_type({f64_type(), f64_type()});
    globals_[0]["random"] = function_type({f64_type()});
    globals_[0]["array_push_f64"] = function_type({array_type(f64_type()), f64_type(),
                                                   array_type(f64_type())});
    globals_[0]["array_get_f64"] = function_type({array_type(f64_type()), i32_type(), f64_type()});
    globals_[0]["array_set_f64"] = function_type({array_type(f64_type()), i32_type(), f64_type(),
                                                  array_type(f64_type())});
    globals_[0]["dot"] = function_type({array_type(f64_type()), array_type(f64_type()), f64_type()});
    globals_[0]["array_len_f64"] = function_type({array_type(f64_type()), i32_type()});
    globals_[0]["min_f64"] = function_type({f64_type(), f64_type(), f64_type()});
    globals_[0]["max_f64"] = function_type({f64_type(), f64_type(), f64_type()});
    globals_[0]["is_nan"] = function_type({f64_type(), bool_type()});
    globals_[0]["is_finite"] = function_type({f64_type(), bool_type()});
    globals_[0]["lerp"] = function_type({f64_type(), f64_type(), f64_type(), f64_type()});
    globals_[0]["reverse_f64"] = function_type({array_type(f64_type()), array_type(f64_type())});
    globals_[0]["array_push"] = function_type({array_type(i32_type()), i32_type(),
                                               array_type(i32_type())});
    globals_[0]["array_len"] = function_type({array_type(i32_type()), i32_type()});
    globals_[0]["input"] = function_type({string_type()});
    globals_[0]["read_file"] = function_type({string_type(), string_type()});
    globals_[0]["write_file"] = function_type({string_type(), string_type(), unit_type()});
    globals_[0]["http_get"] = function_type({string_type(), string_type()});
    globals_[0]["http_post"] = function_type({string_type(), string_type(), string_type()});
    globals_[0]["map_new"] = function_type({named_type("Map")});
    globals_[0]["map_put"] = function_type({named_type("Map"), i32_type(), i32_type(),
                                            named_type("Map")});
    globals_[0]["map_get"] = function_type({named_type("Map"), i32_type(), i32_type()});
    globals_[0]["map_len"] = function_type({named_type("Map"), i32_type()});
    globals_[0]["map_contains"] = function_type({named_type("Map"), i32_type(), bool_type()});

    collect_aliases(module);
    declare(module);
    check_traits(module);
    for (const ast::Item& item : module.items) {
        if (const auto* function = std::get_if<ast::FnItem>(&item.node)) {
            check_function(*function);
        } else if (const auto* implementation = std::get_if<ast::ImplItem>(&item.node)) {
            for (const ast::FnItem& method : implementation->methods) {
                check_function(method, implementation->target + "::" + method.name);
            }
        } else if (const auto* trait = std::get_if<ast::TraitItem>(&item.node)) {
            for (const ast::TraitMethod& method : trait->methods) {
                if (method.body.has_value()) {
                    check_trait_default(method, trait->name);
                }
            }
        }
    }
    for (auto& [id, type] : program_.expressions) {
        type = unifier_.normalize(type);
    }
    for (auto& [name, type] : program_.globals) {
        type = unifier_.normalize(type);
    }
    return program_;
}

void TypeChecker::declare(const ast::Module& module) {
    for (const ast::Item& item : module.items) {
        const auto* function = std::get_if<ast::FnItem>(&item.node);
        if (function == nullptr) {
            if (const auto* structure = std::get_if<ast::StructItem>(&item.node)) {
                std::vector<std::string> names;
                std::vector<Type> types;
                for (const ast::Param& field : structure->fields) {
                    names.push_back(field.name);
                    types.push_back(type_from_name(field.type_name.value_or("i32")));
                }
                field_names_[structure->name] = std::move(names);
                field_types_[structure->name] = std::move(types);
                public_fields_[structure->name] = structure->public_fields;
                if (structure->parent.has_value()) {
                    class_parents_[structure->name] = *structure->parent;
                }
            } else if (const auto* enumeration = std::get_if<ast::EnumItem>(&item.node)) {
                for (const std::string& variant : enumeration->variants) {
                    const usize opening = variant.find('(');
                    variant_owner_[std::string{variant.substr(0U, opening)}] = enumeration->name;
                }
            } else if (const auto* trait = std::get_if<ast::TraitItem>(&item.node)) {
                traits_[trait->name] = trait;
                for (const ast::TraitMethod& method : trait->methods) {
                    const std::vector<Type> parts{named_type(trait->name),
                                                  type_from_name(method.return_type.value_or("unit"))};
                    program_.globals[trait->name + "::" + method.name] = function_type(parts);
                }
            } else if (const auto* implementation = std::get_if<ast::ImplItem>(&item.node)) {
                current_self_type_ = implementation->target;
                if (implementation->trait_name.has_value()) {
                    trait_impls_[implementation->target].push_back(*implementation->trait_name);
                }
                for (const auto& [name, value] : implementation->constants) {
                    constant_exprs_[implementation->target + "::" + name] = &value;
                }
                for (const ast::FnItem& method : implementation->methods) {
                    std::vector<Type> parts{type_from_name(implementation->target)};
                    for (const ast::Param& parameter : method.parameters) {
                        if (parameter.name == "self" && !parameter.type_name.has_value()) {
                            continue;
                        }
                        parts.push_back(type_from_name(parameter.type_name.value_or("i32")));
                    }
                    parts.push_back(method.return_type.has_value()
                                        ? type_from_name(*method.return_type)
                                        : unit_type());
                    const std::string mangled = implementation->target + "::" + method.name;
                    method_owner_[mangled] = implementation->target;
                    method_public_[mangled] =
                        method.is_public || implementation->trait_name.has_value();
                    program_.globals[mangled] = function_type(parts);
                    globals_[0][mangled] = program_.globals[mangled];
                }
            }
            continue;
        }
        generics_.clear();
        auto& variables = generic_vars_[function->name];
        variables.clear();
        for (const std::string& parameter : function->generics) {
            const Type variable = variable_type(unifier_.fresh());
            generics_[parameter] = variable;
            variables[parameter] = variable;
        }
        function_bounds_[function->name] = function->generic_bounds;
        std::vector<Type> parts;
        for (const ast::Param& parameter : function->parameters) {
            parts.push_back(type_from_name(parameter.type_name.value_or("i32")));
        }
        parts.push_back(function->return_type.has_value()
                            ? type_from_name(*function->return_type)
                            : unit_type());
        const Type signature = function_type(std::move(parts));
        program_.globals[function->name] = signature;
        globals_[0][function->name] = signature;
    }
}

void TypeChecker::check_traits(const ast::Module& module) {
    for (const ast::Item& item : module.items) {
        const auto* implementation = std::get_if<ast::ImplItem>(&item.node);
        if (implementation == nullptr || !implementation->trait_name.has_value()) {
            continue;
        }
        const auto found = traits_.find(*implementation->trait_name);
        if (found == traits_.end()) {
            report(item.span, TypeError{zephyr::format("unknown trait '{}'",
                                                       *implementation->trait_name),
                                        "declare the trait before implementing it", item.span});
            continue;
        }
        if (found->second->associated_type.has_value() &&
            implementation->associated_types.find(*found->second->associated_type) ==
                implementation->associated_types.end()) {
            report(item.span,
                   TypeError{zephyr::format("impl {} is missing associated type '{}'",
                                            implementation->target,
                                            *found->second->associated_type),
                             "", item.span});
        }
        for (const auto& [name, type] : found->second->constants) {
            (void)type;
            const bool provided = std::any_of(implementation->constants.begin(),
                                              implementation->constants.end(),
                                              [&](const auto& entry) { return entry.first == name; });
            if (!provided) {
                report(item.span,
                       TypeError{zephyr::format("impl {} is missing constant '{}'",
                                                implementation->target, name),
                                 "", item.span});
            }
        }
        for (const ast::TraitMethod& required : found->second->methods) {
            const ast::FnItem* provided = nullptr;
            for (const ast::FnItem& method : implementation->methods) {
                if (method.name == required.name) {
                    provided = &method;
                    break;
                }
            }
            if (provided == nullptr) {
                if (!required.body.has_value()) {
                    report(item.span,
                           TypeError{zephyr::format("impl {} does not implement {}::{}",
                                                    implementation->target,
                                                    *implementation->trait_name, required.name),
                                     "add the missing method to the impl block", item.span});
                }
                continue;
            }
            const usize expected_parameters = required.parameters.size();
            if (provided->parameters.size() != expected_parameters) {
                report(item.span,
                       TypeError{zephyr::format("method {} expects {} parameters, found {}",
                                                required.name, expected_parameters,
                                                provided->parameters.size()),
                                 "", item.span});
                continue;
            }
            for (usize index = 0; index < expected_parameters; ++index) {
                if (!required.parameters[index].type_name.has_value() ||
                    !provided->parameters[index].type_name.has_value()) {
                    continue;
                }
                const Type expected = type_from_name(*required.parameters[index].type_name);
                const Type actual = type_from_name(*provided->parameters[index].type_name);
                if (!same_type(expected, actual)) {
                    report(item.span,
                           TypeError{zephyr::format("parameter {} of {} must be {}, found {}",
                                                    index, required.name, type_name(expected),
                                                    type_name(actual)),
                                     "", item.span});
                }
            }
            const std::string expected_return = required.return_type.value_or("unit");
            const std::string actual_return = provided->return_type.value_or("unit");
            if (!same_type(type_from_name(expected_return), type_from_name(actual_return))) {
                report(item.span,
                       TypeError{zephyr::format("method {} must return {}, found {}",
                                                required.name, expected_return, actual_return),
                                 "", item.span});
            }
        }
    }
}

void TypeChecker::collect_aliases(const ast::Module& module) {
    const auto join = [](const std::vector<std::string>& path) {
        std::string result;
        for (const std::string& segment : path) {
            if (!result.empty()) {
                result += "::";
            }
            result += segment;
        }
        return result;
    };
    const auto unmangle_builtin = [&](std::string target) {
        return target.starts_with("builtins::") ? target.substr(10U) : target;
    };
    for (const ast::Item& item : module.items) {
        if (const auto* use = std::get_if<ast::UseItem>(&item.node)) {
            const std::string target = unmangle_builtin(join(use->path));
            const std::string alias = use->alias.value_or(use->path.back());
            aliases_[alias] = target;
        } else if (const auto* from = std::get_if<ast::FromItem>(&item.node)) {
            const std::string target = unmangle_builtin(join(from->path) + "::" + from->name);
            aliases_[from->alias.value_or(from->name)] = target;
        } else if (const auto* import = std::get_if<ast::ImportItem>(&item.node)) {
            const std::string target = unmangle_builtin(join(import->path));
            aliases_[import->alias.value_or(import->path.back())] = target;
        }
    }
}

void TypeChecker::check_trait_default(const ast::TraitMethod& method,
                                      std::string_view trait_name) {
    current_self_type_ = std::string{trait_name};
    generics_.clear();
    current_return_ = type_from_name(method.return_type.value_or("unit"));
    Env environment = globals_;
    environment.push_back({});
    environment.back()["self"] = named_type(std::string{trait_name});
    for (const ast::Param& parameter : method.parameters) {
        if (parameter.name == "self") {
            continue;
        }
        environment.back()[parameter.name] =
            type_from_name(parameter.type_name.value_or("i32"));
    }
    const Type body_type = infer_block(method.body.value(), environment);
    const auto matched = unifier_.unify(body_type, current_return_);
    if (!matched.has_value()) {
        report(Span{}, matched.error());
    }
}

void TypeChecker::check_function(const ast::FnItem& function, std::string_view name) {
    const std::string effective_name = name.empty() ? function.name : std::string{name};
    const auto owner = method_owner_.find(effective_name);
    current_self_type_ = owner != method_owner_.end() ? owner->second : "";
    generics_.clear();
    const auto saved = generic_vars_.find(function.name);
    if (saved != generic_vars_.end()) {
        generics_ = saved->second;
    }
    const auto declared = program_.globals.find(effective_name);
    current_return_ = declared == program_.globals.end()
                          ? unit_type()
                          : declared->second.args.back();

    Env environment = globals_;
    environment.push_back({});
    bool has_self = false;
    for (usize index = 0; index < function.parameters.size(); ++index) {
        const ast::Param& parameter = function.parameters[index];
        if (parameter.name == "self") {
            has_self = true;
        }
        const Type parameter_type = parameter.name == "self" && !parameter.type_name.has_value()
                                        ? named_type(current_self_type_)
                                        : type_from_name(parameter.type_name.value_or("i32"));
        environment.back()[parameter.name] = parameter_type;
    }
    if (!current_self_type_.empty() && !has_self) {
        environment.back()["self"] = named_type(current_self_type_);
    }
    const Type body_type = infer_block(function.body, environment);
    if (function.body.tail != nullptr) {
        const auto unified = unifier_.unify(body_type, current_return_);
        if (!unified.has_value()) {
            report(function.body.tail->span, unified.error());
        }
    }
}

Type TypeChecker::type_from_name(std::string_view name) const {
    if (name.size() >= 2U && name.front() == '[' && name.back() == ']') {
        return array_type(type_from_name(name.substr(1U, name.size() - 2U)));
    }
    if (name == "Self" && !current_self_type_.empty()) {
        return named_type(current_self_type_);
    }
    if (name == "i32" || name == "int") return i32_type();
    if (name == "i64") return i64_type();
    if (name == "f64" || name == "float") return f64_type();
    if (name == "bool") return bool_type();
    if (name == "str" || name == "string") return string_type();
    if (name == "char") return char_type();
    if (name == "unit" || name == "void") return unit_type();
    const auto generic = generics_.find(std::string{name});
    if (generic != generics_.end()) {
        return generic->second;
    }
    return named_type(std::string{name});
}

Type TypeChecker::lookup(std::string_view name, const Env& environment) const {
    for (auto scope = environment.rbegin(); scope != environment.rend(); ++scope) {
        const auto found = scope->find(std::string{name});
        if (found != scope->end()) {
            return unifier_.resolve(found->second);
        }
    }
    return error_type();
}

void TypeChecker::record(const ast::Expr& expression, const Type& type) {
    program_.expressions[expression.id] = unifier_.normalize(type);
}

void TypeChecker::report(Span span, const TypeError& error) {
    ++program_.error_count;
    diagnostics_.error(file_, span,
                      error.message + (error.suggestion.empty() ? "" : " - " + error.suggestion));
}

std::string TypeChecker::suggest(std::string_view name, const Env& environment) const {
    std::string best;
    usize best_distance = 3U;
    for (const auto& scope : environment) {
        for (const auto& [candidate, type] : scope) {
            (void)type;
            const usize distance = edit_distance(name, candidate);
            if (distance < best_distance) {
                best_distance = distance;
                best = candidate;
            }
        }
    }
    if (best.empty()) {
        return "";
    }
    return zephyr::format("did you mean '{}'?", best);
}

} // namespace zephyr::typecheck
