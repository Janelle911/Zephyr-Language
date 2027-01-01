// ============================================================================
// File: src/ast/pretty.cpp
// Purpose: Pretty-printer implementation
// ============================================================================

#include "pretty.hpp"

#include <algorithm>
#include <string_view>

#include "../support/format.hpp"
#include "../support/visitor.hpp"

namespace zephyr::ast {
namespace {

[[nodiscard]] std::string_view binary_name(BinaryExpr::Op op) {
    switch (op) {
    case BinaryExpr::Op::Add: return "+";
    case BinaryExpr::Op::Sub: return "-";
    case BinaryExpr::Op::Mul: return "*";
    case BinaryExpr::Op::Div: return "/";
    case BinaryExpr::Op::Mod: return "%";
    case BinaryExpr::Op::Eq: return "==";
    case BinaryExpr::Op::NotEq: return "!=";
    case BinaryExpr::Op::Lt: return "<";
    case BinaryExpr::Op::Gt: return ">";
    case BinaryExpr::Op::LtEq: return "<=";
    case BinaryExpr::Op::GtEq: return ">=";
    case BinaryExpr::Op::And: return "&&";
    case BinaryExpr::Op::Or: return "||";
    case BinaryExpr::Op::Shl: return "<<";
    case BinaryExpr::Op::Shr: return ">>";
    case BinaryExpr::Op::Assign: return "=";
    case BinaryExpr::Op::AddAssign: return "+=";
    case BinaryExpr::Op::SubAssign: return "-=";
    case BinaryExpr::Op::MulAssign: return "*=";
    case BinaryExpr::Op::DivAssign: return "/=";
    }
    return "?";
}

[[nodiscard]] std::string_view unary_name(UnaryExpr::Op op) {
    switch (op) {
    case UnaryExpr::Op::Neg: return "-";
    case UnaryExpr::Op::Not: return "!";
    case UnaryExpr::Op::Deref: return "*";
    case UnaryExpr::Op::Ref: return "&";
    }
    return "?";
}

[[nodiscard]] std::string join(const std::vector<std::string>& parts,
                               std::string_view separator) {
    std::string result;
    for (usize index = 0; index < parts.size(); ++index) {
        if (index != 0U) {
            result += separator;
        }
        result += parts[index];
    }
    return result;
}

} // namespace

std::string PrettyPrinter::pad(i32 indent) {
    const usize width = indent > 0 ? static_cast<usize>(indent * 2) : 0U;
    return std::string(width, ' ');
}

std::string PrettyPrinter::print(const Module& module) {
    std::string output;
    for (const Item& entry : module.items) {
        item(entry, output, 0);
        output += '\n';
    }
    return output;
}

void PrettyPrinter::item(const Item& entry, std::string& output, i32 indent) const {
    std::visit(Overloaded{
                   [&](const FnItem& function) { function_body(function, output, indent); },
                   [&](const StructItem& structure) {
                       output += pad(indent) + (structure.is_public ? "pub " : "") +
                                 (structure.is_class ? "class " : "struct ") + structure.name;
                       if (structure.parent.has_value()) {
                           output += " extends " + *structure.parent;
                       }
                       if (!structure.generics.empty()) {
                           output += "<" + join(structure.generics, ", ") + ">";
                       }
                       output += " { ";
                       for (const Param& field : structure.fields) {
                           const bool visible = std::find(structure.public_fields.begin(),
                                                          structure.public_fields.end(),
                                                          field.name) != structure.public_fields.end();
                           output += (visible ? "pub " : "") + field.name + ": " +
                                     field.type_name.value_or("?") + ", ";
                       }
                       output += "}\n";
                   },
                   [&](const EnumItem& enumeration) {
                       output += pad(indent) + (enumeration.is_public ? "pub " : "") +
                                 "enum " + enumeration.name + " { " +
                                 join(enumeration.variants, ", ") + " }\n";
                   },
                   [&](const TraitItem& trait) {
                       output += pad(indent) + (trait.is_public ? "pub " : "") +
                                 "trait " + trait.name + " {\n";
                       for (const TraitMethod& method : trait.methods) {
                           output += pad(indent + 1) + "fn " + method.name + "()";
                           if (method.return_type.has_value()) {
                               output += " -> " + *method.return_type;
                           }
                           output += ";\n";
                       }
                       output += pad(indent) + "}\n";
                   },
                   [&](const ModItem& mod) {
                       output += pad(indent) + "mod " + mod.name + ";\n";
                   },
                   [&](const UseItem& use) {
                       output += pad(indent) + "use ";
                       for (usize index = 0; index < use.path.size(); ++index) {
                           if (index != 0U) output += "::";
                           output += use.path[index];
                       }
                       if (use.alias.has_value()) output += " as " + *use.alias;
                       output += ";\n";
                   },
                   [&](const FromItem& from) {
                       output += pad(indent) + "from ";
                       for (usize index = 0; index < from.path.size(); ++index) {
                           if (index != 0U) output += "::";
                           output += from.path[index];
                       }
                       output += " import " + from.name;
                       if (from.alias.has_value()) output += " as " + *from.alias;
                       output += ";\n";
                   },
                   [&](const ImportItem& import) {
                       output += pad(indent) + "import ";
                       for (usize index = 0; index < import.path.size(); ++index) {
                           if (index != 0U) output += "::";
                           output += import.path[index];
                       }
                       if (import.alias.has_value()) output += " as " + *import.alias;
                       output += ";\n";
                   },
                   [&](const ImplItem& implementation) {
                       output += pad(indent) + "impl " + implementation.target;
                       if (implementation.trait_name.has_value()) {
                           output += " for " + *implementation.trait_name;
                       }
                       output += " {\n";
                       for (const FnItem& method : implementation.methods) {
                           function_body(method, output, indent + 1);
                       }
                       output += pad(indent) + "}\n";
                   },
               },
               entry.node);
}

void PrettyPrinter::function(const FnItem& function, std::string& output, i32 indent) const {
    function_body(function, output, indent);
}

void PrettyPrinter::function_body(const FnItem& function, std::string& output, i32 indent) const {
    output += pad(indent);
    if (function.is_public) {
        output += "pub ";
    }
    if (function.is_async) {
        output += "async ";
    }
    output += "fn " + function.name;
    if (!function.generics.empty()) {
        output += "<" + join(function.generics, ", ") + ">";
    }
    output += "(";
    for (usize index = 0; index < function.parameters.size(); ++index) {
        if (index != 0U) {
            output += ", ";
        }
        const Param& parameter = function.parameters[index];
        if (parameter.is_mutable) {
            output += "mut ";
        }
        output += parameter.name;
        if (parameter.type_name.has_value()) {
            output += ": " + *parameter.type_name;
        }
    }
    output += ")";
    if (function.return_type.has_value()) {
        output += " -> " + *function.return_type;
    }
    output += " {\n";
    block(function.body, output, indent + 1);
    output += pad(indent) + "}\n";
}

void PrettyPrinter::block(const BlockExpr& body, std::string& output, i32 indent) const {
    for (const Stmt& statement : body.statements) {
        output += pad(indent);
        this->statement(statement, output, 0);
    }
    if (body.tail != nullptr) {
        output += pad(indent);
        expression(*body.tail, output, 0);
        output += '\n';
    }
}

void PrettyPrinter::statement(const Stmt& value, std::string& output, i32 indent) const {
    std::visit(Overloaded{
                   [&](const LetStmt& let_statement) {
                       output += "let ";
                       if (let_statement.is_mutable) {
                           output += "mut ";
                       }
                       output += let_statement.name;
                       if (let_statement.type_name.has_value()) {
                           output += ": " + *let_statement.type_name;
                       }
                       if (let_statement.initializer.has_value()) {
                           output += " = ";
                           expression(*let_statement.initializer, output, indent);
                       }
                       output += ";\n";
                   },
                   [&](const ExprStmt& expression_statement) {
                       expression(expression_statement.expression, output, indent);
                       if (expression_statement.has_semicolon) {
                           output += ';';
                       }
                       output += '\n';
                   },
                   [&](const ReturnStmt& return_statement) {
                       output += "return";
                       if (return_statement.value.has_value()) {
                           output += ' ';
                           expression(*return_statement.value, output, indent);
                       }
                       output += ";\n";
                   },
                   [&](const BreakStmt&) { output += "break;\n"; },
                   [&](const ContinueStmt&) { output += "continue;\n"; },
               },
               value.node);
}

void PrettyPrinter::expression(const Expr& value, std::string& output, i32 indent) const {
    std::visit(Overloaded{
                   [&](const IntLiteral& literal) { output += zephyr::format("{}", literal.value); },
                   [&](const FloatLiteral& literal) { output += zephyr::format("{}", literal.value); },
                   [&](const BoolLiteral& literal) { output += literal.value ? "true" : "false"; },
                   [&](const StringLiteral& literal) { output += zephyr::format("\"{}\"", literal.value); },
                   [&](const CharLiteral& literal) { output += zephyr::format("'\\u{:x}'", literal.value); },
                   [&](const Identifier& identifier) { output += identifier.name; },
                   [&](const BinaryExpr& binary) {
                       expression(*binary.lhs, output, indent);
                       output += " ";
                       output += binary_name(binary.op);
                       output += " ";
                       expression(*binary.rhs, output, indent);
                   },
                   [&](const UnaryExpr& unary) {
                       output += unary_name(unary.op);
                       expression(*unary.operand, output, indent);
                   },
                   [&](const CallExpr& call) {
                       expression(*call.callee, output, indent);
                       output += '(';
                       for (usize index = 0; index < call.arguments.size(); ++index) {
                           if (index != 0U) {
                               output += ", ";
                           }
                           expression(call.arguments[index], output, indent);
                       }
                       output += ')';
                   },
                   [&](const FieldExpr& field) {
                       expression(*field.object, output, indent);
                       output += "." + field.field;
                   },
                   [&](const IndexExpr& index) {
                       expression(*index.object, output, indent);
                       output += '[';
                       expression(*index.index, output, indent);
                       output += ']';
                   },
                   [&](const BlockExpr& inner) {
                       output += "{\n";
                       block(inner, output, indent + 1);
                       output += pad(indent) + "}";
                   },
                   [&](const IfExpr& conditional) {
                       output += "if ";
                       expression(*conditional.condition, output, indent);
                       output += " {\n";
                       block(conditional.then_branch, output, indent + 1);
                       output += pad(indent) + "}";
                       if (conditional.else_branch.has_value()) {
                           output += " else {\n";
                           block(*conditional.else_branch, output, indent + 1);
                           output += pad(indent) + "}";
                       }
                   },
                   [&](const WhileExpr& loop) {
                       output += "while ";
                       expression(*loop.condition, output, indent);
                       output += " {\n";
                       block(loop.body, output, indent + 1);
                       output += pad(indent) + "}";
                   },
                   [&](const LoopExpr& loop) {
                       output += "loop {\n";
                       block(loop.body, output, indent + 1);
                       output += pad(indent) + "}";
                   },
                   [&](const RangeExpr& range) {
                       expression(*range.start, output, indent);
                       output += range.inclusive ? "..=" : "..";
                       expression(*range.end, output, indent);
                   },
                   [&](const ForExpr& loop) {
                       output += "for " + loop.name + " in ";
                       expression(*loop.range, output, indent);
                       output += " {\n";
                       block(loop.body, output, indent + 1);
                       output += pad(indent) + "}";
                   },
                   [&](const MatchExpr& match) {
                       output += "match ";
                       expression(*match.scrutinee, output, indent);
                       output += " {\n";
                       for (const MatchArm& arm : match.arms) {
                           output += pad(indent + 1);
                           pattern(arm.pattern, output);
                           if (arm.guard.has_value()) {
                               output += " if ";
                               expression(*arm.guard, output, indent + 1);
                           }
                           output += " => ";
                           expression(arm.body, output, indent + 1);
                           output += ",\n";
                       }
                       output += pad(indent) + "}";
                   },
                   [&](const ClosureExpr& closure) {
                       output += "|" + join(closure.parameters, ", ") + "| ";
                       expression(*closure.body, output, indent);
                   },
                   [&](const AwaitExpr& awaited) {
                       expression(*awaited.operand, output, indent);
                       output += ".await";
                   },
                   [&](const CastExpr& cast) {
                       expression(*cast.operand, output, indent);
                       output += " as " + cast.target_type;
                   },
                   [&](const ArrayExpr& array) {
                       output += '[';
                       for (usize index = 0; index < array.elements.size(); ++index) {
                           if (index != 0U) {
                               output += ", ";
                           }
                           expression(array.elements[index], output, indent);
                       }
                       output += ']';
                   },
                   [&](const TupleExpr& tuple) {
                       output += '(';
                       for (usize index = 0; index < tuple.elements.size(); ++index) {
                           if (index != 0U) {
                               output += ", ";
                           }
                           expression(tuple.elements[index], output, indent);
                       }
                       output += ')';
                   },
                   [&](const PathExpr& path) { output += join(path.segments, "::"); },
                   [&](const StructLiteral& literal) {
                       output += literal.name + " { ";
                       for (usize index = 0; index < literal.fields.size(); ++index) {
                           if (index != 0U) {
                               output += ", ";
                           }
                           output += literal.fields[index].first + ": ";
                           expression(literal.fields[index].second, output, indent);
                       }
                       output += " }";
                   },
                   [&](const VariantExpr& variant) {
                       output += variant.name + "(";
                       for (usize index = 0; index < variant.arguments.size(); ++index) {
                           if (index != 0U) {
                               output += ", ";
                           }
                           expression(variant.arguments[index], output, indent);
                       }
                       output += ')';
                   },
               },
               value.node);
}

void PrettyPrinter::pattern(const Pattern& value, std::string& output) const {
    std::visit(Overloaded{
                   [&](const WildcardPattern&) { output += "_"; },
                   [&](const LiteralPattern& literal) { output += zephyr::format("{}", literal.value); },
                   [&](const BindingPattern& binding) { output += binding.name; },
                   [&](const VariantPattern& variant) {
                       output += variant.name;
                       if (!variant.bindings.empty()) {
                           output += "(" + join(variant.bindings, ", ") + ")";
                       }
                   },
               },
               value.node);
}

} // namespace zephyr::ast
