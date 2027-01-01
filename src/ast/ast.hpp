// ============================================================================
// File: src/ast/ast.hpp
// Purpose: Immutable-style AST nodes built from std::variant
// ============================================================================
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "../support/diagnostic.hpp"
#include "../support/types.hpp"

namespace zephyr::ast {

/// Stable identity for an expression node (used by the type checker).
using ExprId = usize;

struct Expr;
struct Stmt;
struct Item;
struct BlockExpr;
struct Pattern;
struct MatchArm;

// ---- Expressions -----------------------------------------------------------

/// Integer literal, value stored as unsigned bits.
struct IntLiteral {
    u64 value;
};

/// Floating point literal.
struct FloatLiteral {
    f64 value;
};

/// Boolean literal.
struct BoolLiteral {
    bool value;
};

/// Decoded string literal.
struct StringLiteral {
    std::string value;
};

/// Decoded character literal.
struct CharLiteral {
    u32 value;
};

/// Simple identifier reference.
struct Identifier {
    std::string name;
};

/// Binary operation.
struct BinaryExpr {
    enum class Op {
        Add, Sub, Mul, Div, Mod, Eq, NotEq, Lt, Gt, LtEq, GtEq,
        And, Or, Shl, Shr, Assign, AddAssign, SubAssign, MulAssign, DivAssign,
    };
    Op op;
    std::unique_ptr<Expr> lhs;
    std::unique_ptr<Expr> rhs;
};

/// Unary operation.
struct UnaryExpr {
    enum class Op { Neg, Not, Deref, Ref };
    Op op;
    std::unique_ptr<Expr> operand;
};

/// Function or method call.
struct CallExpr {
    std::unique_ptr<Expr> callee;
    std::vector<Expr> arguments;
};

/// Field access (`.name`).
struct FieldExpr {
    std::unique_ptr<Expr> object;
    std::string field;
};

/// Index access (`[expr]`).
struct IndexExpr {
    std::unique_ptr<Expr> object;
    std::unique_ptr<Expr> index;
};

/// Block with statements and an optional tail expression.
struct BlockExpr {
    std::vector<Stmt> statements;
    std::unique_ptr<Expr> tail;
};

/// Conditional expression.
struct IfExpr {
    std::unique_ptr<Expr> condition;
    BlockExpr then_branch;
    std::optional<BlockExpr> else_branch;
};

/// While loop.
struct WhileExpr {
    std::unique_ptr<Expr> condition;
    BlockExpr body;
};

/// Infinite loop with optional break.
struct LoopExpr {
    BlockExpr body;
};

/// Inclusive or exclusive range expression.
struct RangeExpr {
    std::unique_ptr<Expr> start;
    std::unique_ptr<Expr> end;
    bool inclusive = false;
};

/// For loop over a range.
struct ForExpr {
    std::string name;
    std::unique_ptr<Expr> range;
    BlockExpr body;
};

/// Pattern matching expression.
struct MatchExpr {
    std::unique_ptr<Expr> scrutinee;
    std::vector<MatchArm> arms;
};

/// Anonymous closure.
struct ClosureExpr {
    std::vector<std::string> parameters;
    std::unique_ptr<Expr> body;
};

/// Await expression.
struct AwaitExpr {
    std::unique_ptr<Expr> operand;
};

/// Explicit type cast.
struct CastExpr {
    std::unique_ptr<Expr> operand;
    std::string target_type;
};

/// Array literal.
struct ArrayExpr {
    std::vector<Expr> elements;
};

/// Tuple literal.
struct TupleExpr {
    std::vector<Expr> elements;
};

/// Qualified path such as `foo::bar`.
struct PathExpr {
    std::vector<std::string> segments;
};

/// Struct literal such as `Point { x: 1, y: 2 }`.
struct StructLiteral {
    std::string name;
    std::vector<std::pair<std::string, Expr>> fields;
};

/// Enum variant construction such as `Color::Red(1)`.
struct VariantExpr {
    std::string name;
    std::vector<Expr> arguments;
};

using ExprNode = std::variant<IntLiteral, FloatLiteral, BoolLiteral, StringLiteral, CharLiteral,
                              Identifier, BinaryExpr, UnaryExpr, CallExpr, FieldExpr, IndexExpr,
                              BlockExpr, IfExpr, WhileExpr, LoopExpr, RangeExpr, ForExpr,
                              MatchExpr, ClosureExpr,
                              AwaitExpr, CastExpr, ArrayExpr, TupleExpr, PathExpr, StructLiteral,
                              VariantExpr>;

/// Expression with identity, node payload and source span.
struct Expr {
    ExprId id;
    ExprNode node;
    Span span;
};

// ---- Patterns --------------------------------------------------------------

/// Wildcard pattern `_`.
struct WildcardPattern {};

/// Literal pattern.
struct LiteralPattern {
    u64 value;
};

/// Identifier binding pattern.
struct BindingPattern {
    std::string name;
};

/// Enum variant pattern with optional bindings.
struct VariantPattern {
    std::string name;
    std::vector<std::string> bindings;
};

using PatternNode = std::variant<WildcardPattern, LiteralPattern, BindingPattern, VariantPattern>;

/// Pattern with source span.
struct Pattern {
    PatternNode node;
    Span span;
};

/// One arm of a match expression.
struct MatchArm {
    Pattern pattern;
    Expr body;
    std::optional<Expr> guard;
};

// ---- Statements ------------------------------------------------------------

/// Local binding.
struct LetStmt {
    std::string name;
    bool is_mutable = false;
    std::optional<std::string> type_name;
    std::optional<Expr> initializer;
};

/// Expression statement; semicolon presence distinguishes value statements.
struct ExprStmt {
    Expr expression;
    bool has_semicolon = true;
};

/// Return statement.
struct ReturnStmt {
    std::optional<Expr> value;
};

/// Break statement.
struct BreakStmt {};

/// Continue statement.
struct ContinueStmt {};

using StmtNode = std::variant<LetStmt, ExprStmt, ReturnStmt, BreakStmt, ContinueStmt>;

/// Statement with source span.
struct Stmt {
    StmtNode node;
    Span span;
};

// ---- Items -----------------------------------------------------------------

/// Function parameter.
struct Param {
    std::string name;
    std::optional<std::string> type_name;
    bool is_mutable = false;
    Span span;
};

/// Function or method declaration.
struct FnItem {
    std::string name;
    std::vector<std::string> generics;
    std::unordered_map<std::string, std::string> generic_bounds;
    std::vector<Param> parameters;
    std::optional<std::string> return_type;
    BlockExpr body;
    bool is_async = false;
    bool is_public = false;
};

/// Struct declaration.
struct StructItem {
    std::string name;
    std::optional<std::string> parent;
    std::vector<std::string> generics;
    std::vector<Param> fields;
    std::vector<std::string> public_fields;
    bool is_public = false;
    bool is_class = false;
};

/// Enum declaration.
struct EnumItem {
    std::string name;
    std::vector<std::string> generics;
    std::vector<std::string> variants;
    bool is_public = false;
};

/// Method signature declared by a trait.
struct TraitMethod {
    std::string name;
    std::vector<Param> parameters;
    std::optional<std::string> return_type;
    std::optional<BlockExpr> body;
};

/// Trait declaration.
struct TraitItem {
    std::string name;
    std::optional<std::string> associated_type;
    std::vector<std::pair<std::string, std::string>> constants;
    std::vector<TraitMethod> methods;
    bool is_public = false;
};

/// Trait or struct implementation block.
struct ImplItem {
    std::string target;
    std::optional<std::string> trait_name;
    std::optional<std::string> parent;
    std::unordered_map<std::string, std::string> associated_types;
    std::vector<std::pair<std::string, Expr>> constants;
    std::vector<FnItem> methods;
    bool is_public = false;
};

/// `mod name;` cross-file module marker.
struct ModItem {
    std::string name;
};

/// `use a::b;` or `use a::b as c;`
struct UseItem {
    std::vector<std::string> path;
    std::optional<std::string> alias;
};

/// `from a import b;`
struct FromItem {
    std::vector<std::string> path;
    std::string name;
    std::optional<std::string> alias;
};

/// `import a::b;` or `import a;`
struct ImportItem {
    std::vector<std::string> path;
    std::optional<std::string> alias;
};

using ItemNode = std::variant<FnItem, StructItem, EnumItem, TraitItem, ImplItem, ModItem,
                              UseItem, FromItem, ImportItem>;

/// Top-level item with source span.
struct Item {
    ItemNode node;
    Span span;
};

/// A parsed source module.
struct Module {
    std::vector<Item> items;
    Span span;
};

} // namespace zephyr::ast
