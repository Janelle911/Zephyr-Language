// ============================================================================
// File: src/ir/mir.cpp
// Purpose: HIR to SSA MIR lowering
// ============================================================================

#include "mir.hpp"

#include <unordered_map>
#include <utility>

#include "../support/visitor.hpp"

namespace zephyr::ir {
namespace {

using MirBinaryOp = MirBinary::Op;

[[nodiscard]] std::optional<MirBinaryOp> binary_op(HirBinary::Op op) {
    switch (op) {
    case HirBinary::Op::Add: return MirBinaryOp::Add;
    case HirBinary::Op::Sub: return MirBinaryOp::Sub;
    case HirBinary::Op::Mul: return MirBinaryOp::Mul;
    case HirBinary::Op::Div: return MirBinaryOp::Div;
    case HirBinary::Op::Mod: return MirBinaryOp::Mod;
    case HirBinary::Op::Eq: return MirBinaryOp::Eq;
    case HirBinary::Op::NotEq: return MirBinaryOp::NotEq;
    case HirBinary::Op::Lt: return MirBinaryOp::Lt;
    case HirBinary::Op::Gt: return MirBinaryOp::Gt;
    case HirBinary::Op::LtEq: return MirBinaryOp::LtEq;
    case HirBinary::Op::GtEq: return MirBinaryOp::GtEq;
    case HirBinary::Op::And: return MirBinaryOp::And;
    case HirBinary::Op::Or: return MirBinaryOp::Or;
    }
    return std::nullopt;
}

class MirBuilder {
public:
    explicit MirBuilder(const HirFunction& source) {
        function_.name = source.name;
        function_.value_count = 1U; // zero is reserved as "no result"
        for (const std::string& parameter : source.parameters) {
            const usize value = function_.value_count++;
            environment_[parameter] = value;
            function_.parameters.push_back(parameter);
        }
        const usize result = lower(source.body);
        emit(MirReturn{result}, source.body.span, false);
    }

    [[nodiscard]] MirFunction take() { return std::move(function_); }

private:
    usize emit(MirOp op, const Span& span, bool defines_value) {
        MirInstr instruction;
        instruction.result = defines_value ? function_.value_count++ : 0U;
        instruction.op = std::move(op);
        instruction.span = span;
        function_.instructions.push_back(std::move(instruction));
        return instruction.result;
    }

    [[nodiscard]] usize new_label() { return function_.label_count++; }

    void mark(usize label, const Span& span) {
        emit(MirLabel{label}, span, false);
        current_label_ = label;
    }

    [[nodiscard]] usize lower(const HirExpr& expression) {
        return std::visit(
            Overloaded{
                [&](const HirConst& value) {
                    return emit(MirConst{value.value}, expression.span, true);
                },
                [&](const HirFloat& value) {
                    return emit(MirFloat{value.value}, expression.span, true);
                },
                [&](const HirStr& value) {
                    return emit(MirStr{value.value}, expression.span, true);
                },
                [&](const HirBool& value) {
                    return emit(MirConst{value.value ? 1 : 0}, expression.span, true);
                },
                [&](const HirVar& variable) {
                    const auto found = environment_.find(variable.name);
                    if (found == environment_.end()) {
                        return emit(MirConst{0}, expression.span, true);
                    }
                    const auto is_mutable = mutable_.find(variable.name);
                    if (is_mutable != mutable_.end() && is_mutable->second) {
                        return emit(MirLoadCell{found->second}, expression.span, true);
                    }
                    return found->second;
                },
                [&](const HirAssign& assignment) {
                    const auto found = environment_.find(assignment.name);
                    if (found == environment_.end()) {
                        return emit(MirConst{0}, expression.span, true);
                    }
                    const usize value = lower(*assignment.value);
                    emit(MirStoreCell{found->second, value}, expression.span, false);
                    return value;
                },
                [&](const HirBreak&) {
                    if (loop_stack_.empty()) {
                        return emit(MirConst{0}, expression.span, true);
                    }
                    emit(MirJump{loop_stack_.back().second}, expression.span, false);
                    return emit(MirConst{0}, expression.span, true);
                },
                [&](const HirContinue&) {
                    if (loop_stack_.empty()) {
                        return emit(MirConst{0}, expression.span, true);
                    }
                    emit(MirJump{loop_stack_.back().first}, expression.span, false);
                    return emit(MirConst{0}, expression.span, true);
                },
                [&](const HirBinary& binary) {
                    if (binary.op == HirBinary::Op::And || binary.op == HirBinary::Op::Or) {
                        const bool is_and = binary.op == HirBinary::Op::And;
                        const usize lhs = lower(*binary.lhs);
                        const usize rhs_label = new_label();
                        const usize const_label = new_label();
                        const usize merge_label = new_label();
                        if (is_and) {
                            emit(MirBranch{lhs, rhs_label, const_label}, expression.span, false);
                            mark(rhs_label, expression.span);
                            const usize rhs = lower(*binary.rhs);
                            const usize rhs_predecessor = current_label_;
                            emit(MirJump{merge_label}, expression.span, false);
                            mark(const_label, expression.span);
                            const usize constant =
                                emit(MirConst{0}, expression.span, true);
                            const usize const_predecessor = current_label_;
                            emit(MirJump{merge_label}, expression.span, false);
                            mark(merge_label, expression.span);
                            std::vector<std::pair<usize, usize>> incoming;
                            incoming.emplace_back(constant, const_predecessor);
                            incoming.emplace_back(rhs, rhs_predecessor);
                            return emit(MirPhi{std::move(incoming)}, expression.span, true);
                        }
                        emit(MirBranch{lhs, const_label, rhs_label}, expression.span, false);
                        mark(const_label, expression.span);
                        const usize constant = emit(MirConst{1}, expression.span, true);
                        const usize const_predecessor = current_label_;
                        emit(MirJump{merge_label}, expression.span, false);
                        mark(rhs_label, expression.span);
                        const usize rhs = lower(*binary.rhs);
                        const usize rhs_predecessor = current_label_;
                        emit(MirJump{merge_label}, expression.span, false);
                        mark(merge_label, expression.span);
                        std::vector<std::pair<usize, usize>> incoming;
                        incoming.emplace_back(constant, const_predecessor);
                        incoming.emplace_back(rhs, rhs_predecessor);
                        return emit(MirPhi{std::move(incoming)}, expression.span, true);
                    }
                    const usize lhs = lower(*binary.lhs);
                    const usize rhs = lower(*binary.rhs);
                    const auto mapped = binary_op(binary.op);
                    if (!mapped.has_value()) {
                        return emit(MirConst{0}, expression.span, true);
                    }
                    const bool floating =
                        (binary.lhs->type.has_value() &&
                         binary.lhs->type->kind == typecheck::TypeKind::F64) ||
                        (binary.rhs->type.has_value() &&
                         binary.rhs->type->kind == typecheck::TypeKind::F64);
                    return emit(MirBinary{*mapped, lhs, rhs, floating}, expression.span, true);
                },
                [&](const HirCast& cast) {
                    const usize operand = lower(*cast.operand);
                    const bool to_float = cast.target_type == "f64" || cast.target_type == "float";
                    return emit(MirCast{operand, to_float}, expression.span, true);
                },
                [&](const HirField& field) {
                    const usize object = lower(*field.object);
                    return emit(MirField{object, field.name}, expression.span, true);
                },
                [&](const HirStruct& structure) {
                    std::vector<std::pair<std::string, usize>> fields;
                    for (const auto& [name, value] : structure.fields) {
                        fields.emplace_back(name, lower(value));
                    }
                    return emit(MirStruct{structure.name, structure.parent, std::move(fields)},
                                expression.span, true);
                },
                [&](const HirVariant& variant) {
                    std::vector<usize> arguments;
                    for (const HirExpr& argument : variant.arguments) {
                        arguments.push_back(lower(argument));
                    }
                    return emit(MirVariant{variant.name, std::move(arguments)}, expression.span, true);
                },
                [&](const HirUnary& unary) {
                    const usize operand = lower(*unary.operand);
                    MirUnary::Op op = MirUnary::Op::Neg;
                    switch (unary.op) {
                    case HirUnary::Op::Neg: op = MirUnary::Op::Neg; break;
                    case HirUnary::Op::Not: op = MirUnary::Op::Not; break;
                    case HirUnary::Op::Ref: op = MirUnary::Op::Ref; break;
                    case HirUnary::Op::Deref: op = MirUnary::Op::Deref; break;
                    }
                    return emit(MirUnary{op, operand}, expression.span, true);
                },
                [&](const HirArray& array) {
                    std::vector<usize> elements;
                    for (const HirExpr& item : array.elements) {
                        elements.push_back(lower(item));
                    }
                    return emit(MirNewArray{std::move(elements)}, expression.span, true);
                },
                [&](const HirIndex& index) {
                    const usize object = lower(*index.object);
                    const usize position = lower(*index.index);
                    return emit(MirIndex{object, position}, expression.span, true);
                },
                [&](const HirSetIndex& assignment) {
                    const usize object = lower(*assignment.object);
                    const usize position = lower(*assignment.index);
                    const usize value = lower(*assignment.value);
                    return emit(MirSetIndex{object, position, value}, expression.span, true);
                },
                [&](const HirCall& call) {
                    std::vector<usize> arguments;
                    for (const HirExpr& argument : call.arguments) {
                        arguments.push_back(lower(argument));
                    }
                    if (call.callee.starts_with("$dispatch:")) {
                        return emit(MirDispatch{call.callee, std::move(arguments)},
                                    expression.span, true);
                    }
                    if (call.is_closure) {
                        const usize callee = lower(*call.closure_callee);
                        return emit(MirCallClosure{callee, std::move(arguments)},
                                    expression.span, true);
                    }
                    return emit(MirCall{call.callee, std::move(arguments)}, expression.span, true);
                },
                [&](const HirClosure& closure) {
                    std::vector<usize> captured_values;
                    for (const std::string& name : closure.captured) {
                        HirExpr variable;
                        variable.node = HirVar{name};
                        variable.span = expression.span;
                        captured_values.push_back(lower(variable));
                    }
                    const usize total = captured_values.size() + closure.parameters.size();
                    const usize base = function_.value_count;
                    function_.value_count += total + 1U;
                    const usize entry = new_label();
                    const usize after = new_label();
                    emit(MirJump{after}, expression.span, false);
                    mark(entry, expression.span);
                    emit(MirClosureEntry{base, total}, expression.span, false);

                    std::vector<std::pair<std::string, std::pair<usize, bool>>> previous;
                    for (usize index = 0; index < closure.captured.size(); ++index) {
                        const std::string& name = closure.captured[index];
                        const auto found = environment_.find(name);
                        previous.emplace_back(name,
                                              std::pair<usize, bool>{
                                                  found == environment_.end() ? 0U : found->second,
                                                  mutable_[name]});
                        environment_[name] = base + index;
                        mutable_[name] = false;
                    }
                    for (usize index = 0; index < closure.parameters.size(); ++index) {
                        const std::string& name = closure.parameters[index];
                        const auto found = environment_.find(name);
                        previous.emplace_back(name,
                                              std::pair<usize, bool>{
                                                  found == environment_.end() ? 0U : found->second,
                                                  mutable_[name]});
                        environment_[name] = base + captured_values.size() + index;
                        mutable_[name] = false;
                    }
                    const usize result = lower(*closure.body);
                    emit(MirReturn{result}, expression.span, false);
                    for (const auto& [name, old] : previous) {
                        environment_[name] = old.first;
                        mutable_[name] = old.second;
                    }
                    mark(after, expression.span);
                    return emit(MirMakeClosure{entry, base, std::move(captured_values)},
                                expression.span, true);
                },
                [&](const HirIf& conditional) {
                    const usize condition = lower(*conditional.condition);
                    const usize then_label = new_label();
                    const usize else_label = new_label();
                    const usize merge_label = new_label();
                    emit(MirBranch{condition, then_label, else_label}, expression.span, false);

                    mark(then_label, expression.span);
                    const usize then_value = lower(*conditional.then_branch);
                    const usize then_predecessor = current_label_;
                    emit(MirJump{merge_label}, expression.span, false);

                    mark(else_label, expression.span);
                    const usize else_value = conditional.else_branch != nullptr
                                                 ? lower(*conditional.else_branch)
                                                 : emit(MirConst{0}, expression.span, true);
                    const usize else_predecessor = current_label_;
                    emit(MirJump{merge_label}, expression.span, false);

                    mark(merge_label, expression.span);
                    std::vector<std::pair<usize, usize>> incoming;
                    incoming.emplace_back(then_value, then_predecessor);
                    incoming.emplace_back(else_value, else_predecessor);
                    return emit(MirPhi{std::move(incoming)}, expression.span, true);
                },
                [&](const HirWhile& loop) {
                    const usize header = new_label();
                    const usize body = new_label();
                    const usize exit = new_label();
                    loop_stack_.emplace_back(header, exit);
                    emit(MirJump{header}, expression.span, false);
                    mark(header, expression.span);
                    const usize condition = lower(*loop.condition);
                    emit(MirBranch{condition, body, exit}, expression.span, false);
                    mark(body, expression.span);
                    (void)lower(*loop.body);
                    emit(MirJump{header}, expression.span, false);
                    mark(exit, expression.span);
                    loop_stack_.pop_back();
                    return emit(MirConst{0}, expression.span, true);
                },
                [&](const HirFor&) {
                    HirExpr wrapper;
                    wrapper.node = HirBool{true};
                    wrapper.span = expression.span;
                    HirWhile lowered;
                    lowered.condition = std::make_unique<HirExpr>(std::move(wrapper));
                    lowered.body = std::make_unique<HirExpr>(
                        HirExpr{HirUnit{}, expression.span, std::nullopt});
                    HirExpr wrapper_expr;
                    wrapper_expr.node = std::move(lowered);
                    wrapper_expr.span = expression.span;
                    return lower(wrapper_expr);
                },
                [&](const HirLet& declaration) {
                    const usize value = lower(*declaration.value);
                    const usize binding = declaration.is_mutable
                                              ? emit(MirAlloc{}, expression.span, true)
                                              : value;
                    if (declaration.is_mutable) {
                        emit(MirStoreCell{binding, value}, expression.span, false);
                    }
                    const auto previous = environment_.find(declaration.name);
                    const bool existed = previous != environment_.end();
                    const usize old_value = existed ? previous->second : 0U;
                    const bool old_mutable = mutable_[declaration.name];
                    environment_[declaration.name] = binding;
                    mutable_[declaration.name] = declaration.is_mutable;
                    const usize result = lower(*declaration.body);
                    if (existed) {
                        environment_[declaration.name] = old_value;
                        mutable_[declaration.name] = old_mutable;
                    } else {
                        environment_.erase(declaration.name);
                        mutable_.erase(declaration.name);
                    }
                    return result;
                },
                [&](const HirBlock& block) {
                    usize result = emit(MirConst{0}, expression.span, true);
                    for (const HirExpr& item : block.expressions) {
                        result = lower(item);
                    }
                    return result;
                },
                [&](const HirUnit&) {
                    return emit(MirConst{0}, expression.span, true);
                },
            },
            expression.node);
    }

    MirFunction function_;
    std::unordered_map<std::string, usize> environment_;
    std::unordered_map<std::string, bool> mutable_;
    std::vector<std::pair<usize, usize>> loop_stack_;
    usize current_label_ = 0;
};

} // namespace

MirModule lower_to_mir(const HirModule& module) {
    MirModule result;
    for (const HirFunction& function : module.functions) {
        result.functions.push_back(MirBuilder{function}.take());
    }
    return result;
}

} // namespace zephyr::ir
