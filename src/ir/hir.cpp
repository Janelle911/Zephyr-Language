// ============================================================================
// File: src/ir/hir.cpp
// Purpose: AST to HIR lowering
// ============================================================================

#include "hir.hpp"

#include <memory>
#include <unordered_set>
#include <utility>

#include "../support/visitor.hpp"
#include "../typecheck/infer.hpp"
#include "freevars.hpp"

#include "hir_lower.hpp"

namespace zephyr::ir::detail {

[[nodiscard]] std::optional<HirBinary::Op> binary_op(ast::BinaryExpr::Op op) {
    switch (op) {
    case ast::BinaryExpr::Op::Add:
    case ast::BinaryExpr::Op::AddAssign: return HirBinary::Op::Add;
    case ast::BinaryExpr::Op::Sub:
    case ast::BinaryExpr::Op::SubAssign: return HirBinary::Op::Sub;
    case ast::BinaryExpr::Op::Mul:
    case ast::BinaryExpr::Op::MulAssign: return HirBinary::Op::Mul;
    case ast::BinaryExpr::Op::Div:
    case ast::BinaryExpr::Op::DivAssign: return HirBinary::Op::Div;
    case ast::BinaryExpr::Op::Mod: return HirBinary::Op::Mod;
    case ast::BinaryExpr::Op::Eq: return HirBinary::Op::Eq;
    case ast::BinaryExpr::Op::NotEq: return HirBinary::Op::NotEq;
    case ast::BinaryExpr::Op::Lt: return HirBinary::Op::Lt;
    case ast::BinaryExpr::Op::Gt: return HirBinary::Op::Gt;
    case ast::BinaryExpr::Op::LtEq: return HirBinary::Op::LtEq;
    case ast::BinaryExpr::Op::GtEq: return HirBinary::Op::GtEq;
    case ast::BinaryExpr::Op::And: return HirBinary::Op::And;
    case ast::BinaryExpr::Op::Or: return HirBinary::Op::Or;
    case ast::BinaryExpr::Op::Shl:
    case ast::BinaryExpr::Op::Shr: return std::nullopt;
    case ast::BinaryExpr::Op::Assign: return std::nullopt;
    }
    return std::nullopt;
}

AstToHir::AstToHir(const ast::Module& module, const typecheck::TypedProgram& typed)
    : module_(module), typed_(typed) {}

HirModule AstToHir::lower() {
        HirModule result;
        for (const ast::Item& item : module_.items) {
            if (const auto* trait = std::get_if<ast::TraitItem>(&item.node)) {
                for (const ast::TraitMethod& method : trait->methods) {
                    if (!method.body.has_value()) {
                        continue;
                    }
                    HirFunction lowered;
                    lowered.name = trait->name + "::" + method.name;
                    lowered.parameters.push_back("self");
                    for (const ast::Param& parameter : method.parameters) {
                        if (parameter.name != "self") {
                            lowered.parameters.push_back(parameter.name);
                        }
                    }
                    lowered.body = std::move(*block(*method.body));
                    result.functions.push_back(std::move(lowered));
                }
                continue;
            }
            if (const auto* implementation = std::get_if<ast::ImplItem>(&item.node)) {
                for (const auto& [name, value] : implementation->constants) {
                    HirFunction constant;
                    constant.name = implementation->target + "::" + name;
                    constant.body = expression(value);
                    result.functions.push_back(std::move(constant));
                }
                for (const ast::FnItem& method : implementation->methods) {
                    HirFunction lowered;
                    lowered.name = implementation->target + "::" + method.name;
                    bool has_self = false;
                    for (const ast::Param& parameter : method.parameters) {
                        if (parameter.name == "self") {
                            has_self = true;
                        }
                    }
                    if (!has_self) {
                        lowered.parameters.push_back("self");
                    }
                    for (const ast::Param& parameter : method.parameters) {
                        lowered.parameters.push_back(parameter.name);
                    }
                    lowered.body = std::move(*block(method.body));
                    result.functions.push_back(std::move(lowered));
                }
                continue;
            }
            const auto* function = std::get_if<ast::FnItem>(&item.node);
            if (function == nullptr) {
                continue;
            }
            HirFunction lowered;
            lowered.name = function->name;
            for (const ast::Param& parameter : function->parameters) {
                lowered.parameters.push_back(parameter.name);
            }
            lowered.body = std::move(*block(function->body));
            result.functions.push_back(std::move(lowered));
        }
        return result;
    }

HirExpr AstToHir::make(const Span& span, HirNode node,
                       const ast::Expr* source) const {
        HirExpr result;
        result.node = std::move(node);
        result.span = span;
        if (source != nullptr) {
            const auto found = typed_.expressions.find(source->id);
            if (found != typed_.expressions.end()) {
                result.type = found->second;
            }
        }
        return result;
    }

HirExpr AstToHir::make(const Span& span, HirNode node, const ast::Expr& source) const {
        return make(span, std::move(node), &source);
    }

std::unique_ptr<HirExpr> AstToHir::block(const ast::BlockExpr& source) {
        for (const ast::Stmt& statement : source.statements) {
            const auto* declaration = std::get_if<ast::LetStmt>(&statement.node);
            if (declaration != nullptr && declaration->initializer.has_value() &&
                std::holds_alternative<ast::ClosureExpr>(declaration->initializer->node)) {
                closure_names_.insert(declaration->name);
            }
        }
        std::unique_ptr<HirExpr> current;
        if (source.tail != nullptr) {
            current = std::make_unique<HirExpr>(expression(*source.tail));
        } else {
            current = std::make_unique<HirExpr>(make(Span{}, HirUnit{}));
        }
        for (auto it = source.statements.rbegin(); it != source.statements.rend(); ++it) {
            const ast::Stmt& statement = *it;
            current = std::visit(
                Overloaded{
                    [&](const ast::LetStmt& declaration) {
                        if (declaration.initializer.has_value() &&
                            std::holds_alternative<ast::ClosureExpr>(
                                declaration.initializer->node)) {
                            closure_names_.insert(declaration.name);
                        }
                        HirExpr value = declaration.initializer.has_value()
                                            ? expression(*declaration.initializer)
                                            : make(statement.span, HirUnit{});
                        return std::make_unique<HirExpr>(
                            make(statement.span,
                                 HirLet{declaration.name, std::make_unique<HirExpr>(std::move(value)),
                                        std::move(current), declaration.is_mutable}));
                    },
                    [&](const ast::ExprStmt& expression_statement) {
                        std::vector<HirExpr> sequence;
                        sequence.push_back(expression(expression_statement.expression));
                        sequence.push_back(std::move(*current));
                        return std::make_unique<HirExpr>(make(statement.span, HirBlock{std::move(sequence)}));
                    },
                    [&](const ast::ReturnStmt&) { return std::move(current); },
                    [&](const ast::BreakStmt&) {
                        std::vector<HirExpr> sequence;
                        sequence.push_back(make(statement.span, HirBreak{}));
                        sequence.push_back(std::move(*current));
                        return std::make_unique<HirExpr>(
                            make(statement.span, HirBlock{std::move(sequence)}));
                    },
                    [&](const ast::ContinueStmt&) {
                        std::vector<HirExpr> sequence;
                        sequence.push_back(make(statement.span, HirContinue{}));
                        sequence.push_back(std::move(*current));
                        return std::make_unique<HirExpr>(
                            make(statement.span, HirBlock{std::move(sequence)}));
                    },
                },
                statement.node);
        }
        return current;
    }

std::string AstToHir::callee_name(const ast::Expr& callee) {
        if (const auto* identifier = std::get_if<ast::Identifier>(&callee.node)) {
            return identifier->name;
        }
        if (const auto* path = std::get_if<ast::PathExpr>(&callee.node)) {
            return path->segments.empty() ? "" : path->segments.back();
        }
        return "";
    }


} // namespace zephyr::ir::detail

namespace zephyr::ir {

HirModule lower_to_hir(const ast::Module& module, const typecheck::TypedProgram& typed) {
    return detail::AstToHir{module, typed}.lower();
}

} // namespace zephyr::ir
