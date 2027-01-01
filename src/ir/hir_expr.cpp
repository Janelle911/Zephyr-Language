// ============================================================================
// File: src/ir/hir_expr.cpp
// Purpose: Expression lowering to HIR
// ============================================================================

#include "hir_lower.hpp"

#include <memory>
#include <string>
#include <unordered_set>
#include <utility>

#include "../support/visitor.hpp"
#include "freevars.hpp"

namespace zephyr::ir::detail {

HirExpr AstToHir::expression(const ast::Expr& source) {
        return std::visit(
            Overloaded{
                [&](const ast::IntLiteral& literal) {
                    return make(source.span, HirConst{static_cast<i64>(literal.value)}, source);
                },
                [&](const ast::FloatLiteral& literal) {
                    return make(source.span, HirFloat{literal.value}, source);
                },
                [&](const ast::BoolLiteral& literal) {
                    return make(source.span, HirBool{literal.value}, source);
                },
                [&](const ast::StringLiteral& literal) {
                    return make(source.span, HirStr{literal.value}, source);
                },
                [&](const ast::CharLiteral& literal) {
                    return make(source.span, HirConst{static_cast<i64>(literal.value)}, source);
                },
                [&](const ast::Identifier& identifier) {
                    return make(source.span, HirVar{identifier.name}, source);
                },
                [&](const ast::BinaryExpr& operation) {
                    const auto overload = typed_.call_targets.find(source.id);
                    if (overload != typed_.call_targets.end() &&
                        overload->second.starts_with("overload:")) {
                        HirCall call;
                        call.callee = overload->second.substr(9U);
                        call.arguments.push_back(expression(*operation.lhs));
                        call.arguments.push_back(expression(*operation.rhs));
                        return make(source.span, std::move(call), source);
                    }
                    const auto* target = std::get_if<ast::Identifier>(&operation.lhs->node);
                    const auto* indexed = std::get_if<ast::IndexExpr>(&operation.lhs->node);
                    const bool compound = operation.op == ast::BinaryExpr::Op::AddAssign ||
                                          operation.op == ast::BinaryExpr::Op::SubAssign ||
                                          operation.op == ast::BinaryExpr::Op::MulAssign ||
                                          operation.op == ast::BinaryExpr::Op::DivAssign ||
                                          operation.op == ast::BinaryExpr::Op::Assign;
                    if (compound && (target != nullptr || indexed != nullptr)) {
                        std::unique_ptr<HirExpr> value;
                        if (operation.op == ast::BinaryExpr::Op::Assign) {
                            value = std::make_unique<HirExpr>(expression(*operation.rhs));
                        } else {
                            const auto mapped = binary_op(operation.op);
                            value = std::make_unique<HirExpr>(
                                make(source.span,
                                     HirBinary{*mapped,
                                               std::make_unique<HirExpr>(expression(*operation.lhs)),
                                               std::make_unique<HirExpr>(expression(*operation.rhs))},
                                     source));
                        }
                        if (target != nullptr) {
                            return make(source.span,
                                        HirAssign{target->name, std::move(value)}, source);
                        }
                        return make(source.span,
                                    HirSetIndex{
                                        std::make_unique<HirExpr>(expression(*indexed->object)),
                                        std::make_unique<HirExpr>(expression(*indexed->index)),
                                        std::move(value)},
                                    source);
                    }
                    const auto mapped = binary_op(operation.op);
                    if (!mapped.has_value()) {
                        return make(source.span, HirConst{0}, source);
                    }
                    return make(source.span,
                                HirBinary{*mapped, std::make_unique<HirExpr>(expression(*operation.lhs)),
                                          std::make_unique<HirExpr>(expression(*operation.rhs))},
                                source);
                },
                [&](const ast::CallExpr& call) {
                    HirCall lowered;
                    const auto rewritten = typed_.call_targets.find(call.callee->id);
                    if (rewritten != typed_.call_targets.end() &&
                        rewritten->second.starts_with("$variant:")) {
                        HirVariant variant;
                        const std::string encoded = rewritten->second.substr(9U);
                        variant.name = encoded.substr(encoded.find("::") + 2U);
                        for (const ast::Expr& argument : call.arguments) {
                            variant.arguments.push_back(expression(argument));
                        }
                        return make(source.span, std::move(variant), source);
                    }
                    if (rewritten != typed_.call_targets.end()) {
                        const std::string& target = rewritten->second;
                        const bool static_call = target.starts_with("$static:");
                        lowered.callee = static_call ? target.substr(8U) : target;
                        if (static_call) {
                            lowered.arguments.push_back(
                                make(source.span, HirConst{0}, source));
                        }
                        if (!target.starts_with("$static:") &&
                            !target.starts_with("$variant:") &&
                            !target.starts_with("$const:") &&
                            !target.starts_with("$dispatch:")) {
                            if (const auto* field =
                                    std::get_if<ast::FieldExpr>(&call.callee->node)) {
                                lowered.arguments.push_back(expression(*field->object));
                            }
                        }
                        if (target.starts_with("$dispatch:")) {
                            if (const auto* field =
                                    std::get_if<ast::FieldExpr>(&call.callee->node)) {
                                lowered.arguments.push_back(expression(*field->object));
                            }
                        }
                        for (const ast::Expr& argument : call.arguments) {
                            lowered.arguments.push_back(expression(argument));
                        }
                        return make(source.span, std::move(lowered), source);
                    }
                    if (const auto* field = std::get_if<ast::FieldExpr>(&call.callee->node)) {
                        const auto found = typed_.expressions.find(field->object->id);
                        if (found != typed_.expressions.end() &&
                            found->second.kind == typecheck::TypeKind::Named) {
                            lowered.callee = found->second.name + "::" + field->field;
                            lowered.arguments.push_back(expression(*field->object));
                            for (const ast::Expr& argument : call.arguments) {
                                lowered.arguments.push_back(expression(argument));
                            }
                            return make(source.span, std::move(lowered), source);
                        }
                    }
                    lowered.callee = callee_name(*call.callee);
                    lowered.is_closure = std::holds_alternative<ast::ClosureExpr>(call.callee->node) ||
                                         closure_names_.find(lowered.callee) != closure_names_.end();
                    if (lowered.is_closure) {
                        lowered.closure_callee = std::make_unique<HirExpr>(expression(*call.callee));
                    }
                    for (const ast::Expr& argument : call.arguments) {
                        lowered.arguments.push_back(expression(argument));
                    }
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::BlockExpr& inner) {
                    std::vector<HirExpr> values;
                    values.push_back(std::move(*block(inner)));
                    return make(source.span, HirBlock{std::move(values)}, source);
                },
                [&](const ast::IfExpr& conditional) {
                    HirIf lowered;
                    lowered.condition = std::make_unique<HirExpr>(expression(*conditional.condition));
                    lowered.then_branch = block(conditional.then_branch);
                    if (conditional.else_branch.has_value()) {
                        lowered.else_branch = block(*conditional.else_branch);
                    }
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::WhileExpr& loop) {
                    HirWhile lowered;
                    lowered.condition = std::make_unique<HirExpr>(expression(*loop.condition));
                    lowered.body = block(loop.body);
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::LoopExpr& loop) {
                    HirWhile lowered;
                    lowered.condition = std::make_unique<HirExpr>(make(source.span, HirBool{true}));
                    lowered.body = block(loop.body);
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::MatchExpr& match) {
                    HirExpr scrutinee = expression(*match.scrutinee);
                    const std::string temporary = "$match";
                    std::unique_ptr<HirExpr> current =
                        std::make_unique<HirExpr>(make(source.span, HirConst{0}));
                    for (auto it = match.arms.rbegin(); it != match.arms.rend(); ++it) {
                        HirIf lowered;
                        lowered.condition = std::make_unique<HirExpr>(
                            make(source.span, HirBool{true}));
                        if (const auto* literal = std::get_if<ast::LiteralPattern>(&it->pattern.node)) {
                            lowered.condition = std::make_unique<HirExpr>(
                                make(source.span,
                                     HirBinary{HirBinary::Op::Eq,
                                               std::make_unique<HirExpr>(
                                                   make(source.span, HirVar{temporary})),
                                               std::make_unique<HirExpr>(
                                                   make(source.span,
                                                        HirConst{static_cast<i64>(literal->value)}))}));
                        }
                        auto arm_body = std::make_unique<HirExpr>(expression(it->body));
                        if (const auto* variant =
                                std::get_if<ast::VariantPattern>(&it->pattern.node)) {
                            lowered.condition = std::make_unique<HirExpr>(
                                make(source.span,
                                     HirBinary{HirBinary::Op::Eq,
                                               std::make_unique<HirExpr>(
                                                   make(source.span,
                                                        HirField{std::make_unique<HirExpr>(
                                                                     make(source.span,
                                                                          HirVar{temporary})),
                                                                 "$tag"})),
                                               std::make_unique<HirExpr>(
                                                   make(source.span,
                                                        HirStr{variant->name}))}));
                            usize binding_index = 0;
                            for (const std::string& binding : variant->bindings) {
                                arm_body = std::make_unique<HirExpr>(
                                    make(source.span,
                                         HirLet{binding,
                                                std::make_unique<HirExpr>(
                                                    make(source.span,
                                                         HirField{std::make_unique<HirExpr>(
                                                                      make(source.span,
                                                                           HirVar{temporary})),
                                                                  std::to_string(binding_index++)})),
                                                std::move(arm_body), false}));
                            }
                        }
                        if (it->guard.has_value()) {
                            lowered.condition = std::make_unique<HirExpr>(
                                make(source.span,
                                     HirBinary{HirBinary::Op::And, std::move(lowered.condition),
                                               std::make_unique<HirExpr>(
                                                   expression(*it->guard))}));
                        }
                        lowered.then_branch = std::move(arm_body);
                        lowered.else_branch = std::move(current);
                        current = std::make_unique<HirExpr>(make(source.span, std::move(lowered)));
                    }
                    return make(source.span,
                                HirLet{temporary, std::make_unique<HirExpr>(std::move(scrutinee)),
                                       std::move(current)},
                                source);
                },
                [&](const ast::ForExpr& loop) {
                    const auto* range = std::get_if<ast::RangeExpr>(&loop.range->node);
                    const auto* array = std::get_if<ast::ArrayExpr>(&loop.range->node);
                    if (range == nullptr && array == nullptr) {
                        return make(source.span, HirConst{0}, source);
                    }
                    std::string array_name;
                    if (array != nullptr) {
                        array_name = "$arr" + std::to_string(temp_counter_++);
                    }
                    const std::string end_name = "$end" + std::to_string(temp_counter_++);
                    const std::string index_name = "$idx" + std::to_string(temp_counter_++);
                    auto variable = [&](const std::string& name) {
                        return std::make_unique<HirExpr>(make(source.span, HirVar{name}));
                    };
                    auto element = [&]() {
                        if (array != nullptr) {
                            return std::make_unique<HirExpr>(
                                make(source.span,
                                     HirIndex{variable(array_name), variable(index_name)}));
                        }
                        return variable(index_name);
                    };
                    std::unique_ptr<HirExpr> start_value;
                    if (range != nullptr) {
                        start_value = std::make_unique<HirExpr>(expression(*range->start));
                    } else {
                        start_value = std::make_unique<HirExpr>(make(source.span, HirConst{0}));
                    }
                    auto make_end = [&]() -> HirExpr {
                        if (range != nullptr) {
                            return expression(*range->end);
                        }
                        HirCall length_call;
                        length_call.callee = "array_len";
                        length_call.arguments.push_back(std::move(*variable(array_name)));
                        return make(source.span, std::move(length_call));
                    };

                    HirWhile lowered;
                    lowered.condition = std::make_unique<HirExpr>(
                        make(source.span,
                             HirBinary{range != nullptr && range->inclusive ? HirBinary::Op::LtEq
                                                                             : HirBinary::Op::Lt,
                                       variable(index_name),
                                       std::make_unique<HirExpr>(make_end())}));
                    auto increment = std::make_unique<HirExpr>(
                        make(source.span,
                             HirBinary{HirBinary::Op::Add, variable(index_name),
                                       std::make_unique<HirExpr>(make(source.span, HirConst{1}))}));
                    std::vector<HirExpr> inner_sequence;
                    inner_sequence.push_back(std::move(*block(loop.body)));
                    inner_sequence.push_back(make(source.span,
                                                  HirAssign{index_name, std::move(increment)}));
                    auto inner_block = std::make_unique<HirExpr>(
                        make(source.span, HirBlock{std::move(inner_sequence)}));
                    std::vector<HirExpr> body_sequence;
                    body_sequence.push_back(make(source.span,
                                                 HirLet{loop.name, element(),
                                                        std::move(inner_block), false}));
                    lowered.body = std::make_unique<HirExpr>(
                        make(source.span, HirBlock{std::move(body_sequence)}));

                    auto loop_expression = std::make_unique<HirExpr>(
                        make(source.span, std::move(lowered)));
                    auto index_binding = std::make_unique<HirExpr>(
                        make(source.span,
                             HirLet{index_name, std::move(start_value),
                                    std::move(loop_expression), true}));
                    auto result = make(source.span,
                                       HirLet{end_name,
                                              std::make_unique<HirExpr>(make_end()),
                                              std::move(index_binding), false});
                    if (array != nullptr) {
                        HirArray literal;
                        for (const ast::Expr& item : array->elements) {
                            literal.elements.push_back(expression(item));
                        }
                        result = make(source.span,
                                      HirLet{array_name,
                                             std::make_unique<HirExpr>(
                                                 make(source.span, std::move(literal))),
                                             std::make_unique<HirExpr>(std::move(result)), false},
                                      source);
                    }
                    return result;
                },
                [&](const ast::RangeExpr&) { return make(source.span, HirConst{0}, source); },
                [&](const ast::ClosureExpr& closure) {
                    HirClosure lowered;
                    lowered.parameters = closure.parameters;
                    std::unordered_set<std::string> free;
                    std::unordered_set<std::string> bound;
                    for (const std::string& parameter : closure.parameters) {
                        bound.insert(parameter);
                    }
                    detail::collect_free(*closure.body, free, bound);
                    for (const std::string& name : free) {
                        lowered.captured.push_back(name);
                    }
                    lowered.body = std::make_unique<HirExpr>(expression(*closure.body));
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::AwaitExpr& awaited) {
                    return expression(*awaited.operand);
                },
                [&](const ast::CastExpr& cast) {
                    return make(source.span,
                                HirCast{std::make_unique<HirExpr>(expression(*cast.operand)),
                                        cast.target_type},
                                source);
                },
                [&](const ast::ArrayExpr& array) {
                    HirArray lowered;
                    for (const ast::Expr& item : array.elements) {
                        lowered.elements.push_back(expression(item));
                    }
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::TupleExpr& tuple) {
                    HirArray lowered;
                    for (const ast::Expr& item : tuple.elements) {
                        lowered.elements.push_back(expression(item));
                    }
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::PathExpr& path) {
                    const auto constant = typed_.call_targets.find(source.id);
                    if (constant != typed_.call_targets.end() &&
                        constant->second.starts_with("$const:")) {
                        HirCall call;
                        call.callee = constant->second.substr(7U);
                        return make(source.span, std::move(call), source);
                    }
                    (void)path;
                    return make(source.span, HirConst{0}, source);
                },
                [&](const ast::FieldExpr& field) {
                    return make(source.span,
                                HirField{std::make_unique<HirExpr>(expression(*field.object)),
                                         field.field},
                                source);
                },
                [&](const ast::StructLiteral& literal) {
                    HirStruct lowered;
                    lowered.name = literal.name;
                    const auto class_info = typed_.call_targets.find(source.id);
                    if (class_info != typed_.call_targets.end() &&
                        class_info->second.starts_with("$class:")) {
                        const std::string encoded = class_info->second.substr(7U);
                        const usize separator = encoded.find('|');
                        lowered.parent = separator == std::string::npos
                                             ? ""
                                             : encoded.substr(separator + 1U);
                    }
                    for (const auto& [name, value] : literal.fields) {
                        lowered.fields.emplace_back(name, expression(value));
                    }
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::VariantExpr& variant) {
                    HirVariant lowered;
                    lowered.name = variant.name;
                    for (const ast::Expr& argument : variant.arguments) {
                        lowered.arguments.push_back(expression(argument));
                    }
                    return make(source.span, std::move(lowered), source);
                },
                [&](const ast::IndexExpr& index) {
                    return make(source.span,
                                HirIndex{std::make_unique<HirExpr>(expression(*index.object)),
                                         std::make_unique<HirExpr>(expression(*index.index))},
                                source);
                },
                [&](const ast::UnaryExpr& unary) {
                    HirUnary::Op op = HirUnary::Op::Neg;
                    switch (unary.op) {
                    case ast::UnaryExpr::Op::Neg: op = HirUnary::Op::Neg; break;
                    case ast::UnaryExpr::Op::Not: op = HirUnary::Op::Not; break;
                    case ast::UnaryExpr::Op::Ref: op = HirUnary::Op::Ref; break;
                    case ast::UnaryExpr::Op::Deref: op = HirUnary::Op::Deref; break;
                    }
                    return make(source.span,
                                HirUnary{op,
                                         std::make_unique<HirExpr>(expression(*unary.operand))},
                                source);
                },
            },
            source.node);
    }

} // namespace zephyr::ir::detail
