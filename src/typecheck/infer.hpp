// ============================================================================
// File: src/typecheck/infer.hpp
// Purpose: Type inference driver with diagnostics and suggestions
// ============================================================================
#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "../ast/ast.hpp"
#include "../support/diagnostic.hpp"
#include "unify.hpp"

namespace zephyr::typecheck {

/// Result of type checking: inferred types indexed by expression id.
struct TypedProgram {
    std::unordered_map<ast::ExprId, Type> expressions;         ///< Inferred type per expression.
    std::unordered_map<ast::ExprId, std::string> call_targets; ///< Rewritten callee names.
    std::unordered_map<std::string, Type> globals;     ///< Function and builtin signatures.
    usize error_count = 0;                             ///< Number of reported type errors.
};

/// Hindley-Milner style type checker with unification.
class TypeChecker {
public:
    /// Bind the checker to a source file and diagnostic sink.
    TypeChecker(SourceManager& sources, FileId file, DiagnosticBag& diagnostics);

    /// Check a module and return inferred types for every expression node.
    [[nodiscard]] TypedProgram check(const ast::Module& module);

private:
    using Env = std::vector<std::unordered_map<std::string, Type>>;

    void declare(const ast::Module& module);
    void check_traits(const ast::Module& module);
    void check_trait_default(const ast::TraitMethod& method, std::string_view trait_name);
    void collect_aliases(const ast::Module& module);
    void check_function(const ast::FnItem& function, std::string_view name = {});
    [[nodiscard]] Type infer(const ast::Expr& expression, Env& environment);
    [[nodiscard]] Type infer_call(const ast::CallExpr& call, Span span, Env& environment);
    [[nodiscard]] Type infer_block(const ast::BlockExpr& block, Env& environment);
    void check_statement(const ast::Stmt& statement, Env& environment);
    [[nodiscard]] Type type_from_name(std::string_view name) const;

    [[nodiscard]] Type lookup(std::string_view name, const Env& environment) const;
    void record(const ast::Expr& expression, const Type& type);
    void report(Span span, const TypeError& error);
    [[nodiscard]] std::string suggest(std::string_view name, const Env& environment) const;

    FileId file_;
    DiagnosticBag& diagnostics_;
    Unifier unifier_;
    TypedProgram program_;
    Env globals_;
    std::unordered_map<std::string, Type> generics_;
    std::unordered_map<std::string, std::vector<std::string>> field_names_;
    std::unordered_map<std::string, std::vector<Type>> field_types_;
    std::unordered_map<std::string, std::vector<std::string>> public_fields_;
    std::unordered_map<std::string, bool> method_public_;
    std::unordered_map<std::string, std::string> class_parents_;
    std::unordered_map<std::string, std::string> aliases_;
    std::unordered_map<std::string, std::string> variant_owner_;
    std::unordered_map<std::string, const ast::TraitItem*> traits_;
    std::unordered_map<std::string, std::string> method_owner_;
    std::unordered_map<std::string, std::unordered_map<std::string, Type>> generic_vars_;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> function_bounds_;
    std::unordered_map<std::string, std::vector<std::string>> trait_impls_;
    std::unordered_map<std::string, const ast::Expr*> constant_exprs_;
    std::string current_self_type_;
    Type current_return_ = unit_type();
};

} // namespace zephyr::typecheck
