// ============================================================================
// File: src/parser/parser.cpp
// Purpose: Parser core, statements and item declarations
// ============================================================================

#include "parser.hpp"

#include <algorithm>
#include <memory>

#include "../support/format.hpp"
#include "../support/visitor.hpp"

namespace zephyr::parser {
namespace {

using TokenKind = lexer::TokenKind;

[[nodiscard]] bool starts_item(TokenKind kind) {
    return kind == TokenKind::Fn || kind == TokenKind::Struct ||
           kind == TokenKind::Enum || kind == TokenKind::Trait || kind == TokenKind::Impl ||
           kind == TokenKind::Pub || kind == TokenKind::Async;
}

} // namespace

Parser::Parser(const std::vector<Token>& tokens, FileId file, DiagnosticBag& diagnostics)
    : tokens_(tokens), file_(file), diagnostics_(diagnostics) {}

const Parser::Token& Parser::peek(usize offset) const {
    const usize index = std::min(position_ + offset, tokens_.size() - 1U);
    return tokens_[index];
}

bool Parser::check(TokenKind kind) const { return peek().kind == kind; }

bool Parser::match(TokenKind kind) {
    if (check(kind)) {
        ++position_;
        return true;
    }
    return false;
}

Parser::Token Parser::expect(TokenKind kind, std::string_view message) {
    if (check(kind)) {
        return tokens_[position_++];
    }
    error(message);
    if (peek().kind != TokenKind::Eof) {
        ++position_;
    }
    return Token{kind, {}, peek().span};
}

void Parser::error(std::string_view message) {
    diagnostics_.error(file_, peek().span, std::string{message});
}

void Parser::synchronize() {
    while (!check(TokenKind::Eof)) {
        if (check(TokenKind::Semicolon) || check(TokenKind::RBrace)) {
            ++position_;
            return;
        }
        if (starts_item(peek().kind)) {
            return;
        }
        ++position_;
    }
}

std::optional<ast::Module> Parser::parse_module() {
    ast::Module module;
    while (!check(TokenKind::Eof)) {
        if (match(TokenKind::Semicolon)) {
            continue;
        }
        if (match(TokenKind::ModKw)) {
            const std::string module_name = std::string{
                expect(TokenKind::Identifier, "expected module name").lexeme};
            if (match(TokenKind::Semicolon)) {
                const Span mod_span = tokens_[position_ - 1U].span;
                module.items.push_back(ast::Item{ast::ModItem{module_name}, mod_span});
                continue;
            }
            expect(TokenKind::LBrace, "expected '{' after module name");
            while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
                if (match(TokenKind::Semicolon)) {
                    continue;
                }
                auto inner = parse_item();
                if (inner.has_value()) {
                    if (auto* fn = std::get_if<ast::FnItem>(&inner->node)) {
                        fn->name = module_name + "::" + fn->name;
                    } else if (auto* structure = std::get_if<ast::StructItem>(&inner->node)) {
                        structure->name = module_name + "::" + structure->name;
                    } else if (auto* enumeration = std::get_if<ast::EnumItem>(&inner->node)) {
                        enumeration->name = module_name + "::" + enumeration->name;
                    } else if (auto* trait = std::get_if<ast::TraitItem>(&inner->node)) {
                        trait->name = module_name + "::" + trait->name;
                    } else if (auto* implementation = std::get_if<ast::ImplItem>(&inner->node)) {
                        implementation->target = module_name + "::" + implementation->target;
                    }
                    module.items.push_back(std::move(*inner));
                } else {
                    synchronize();
                }
            }
            expect(TokenKind::RBrace, "expected '}' after module body");
            continue;
        }
        auto parsed = parse_item();
        if (parsed.has_value()) {
            module.items.push_back(std::move(*parsed));
        } else {
            synchronize();
        }
    }
    module.span = tokens_.empty() ? Span{} : tokens_.back().span;
    return module;
}

std::optional<ast::Item> Parser::parse_item() {
    const bool is_public = match(TokenKind::Pub);
    const bool is_async = match(TokenKind::Async);
    const Span span = peek().span;
    if (check(TokenKind::Fn)) {
        return ast::Item{parse_function(is_public, is_async), span};
    }
    if (match(TokenKind::ClassKw)) {
        const Token name = expect(TokenKind::Identifier, "expected class name");
        std::optional<std::string> parent;
        if (check(TokenKind::Identifier) && peek().lexeme == "extends") {
            ++position_;
            parent = parse_type_name();
        }
        std::unordered_map<std::string, std::string> ignored_bounds;
        auto generics = parse_generics(ignored_bounds);
        std::vector<ast::Param> fields;
        std::vector<std::string> public_fields;
        expect(TokenKind::LBrace, "expected '{' after class name");
        while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
            const bool field_public = match(TokenKind::Pub);
            const ast::Param field = parse_param();
            if (field_public) {
                public_fields.push_back(field.name);
            }
            fields.push_back(field);
            match(TokenKind::Comma);
            match(TokenKind::Semicolon);
        }
        expect(TokenKind::RBrace, "expected '}' after class fields");
        return ast::Item{ast::StructItem{std::string{name.lexeme}, std::move(parent),
                                         std::move(generics), std::move(fields),
                                         std::move(public_fields), is_public, true},
                         span};
    }
    if (match(TokenKind::Struct)) {
        const Token name = expect(TokenKind::Identifier, "expected struct name");
        std::unordered_map<std::string, std::string> ignored_bounds;
        auto generics = parse_generics(ignored_bounds);
        std::vector<ast::Param> fields;
        std::vector<std::string> public_fields;
        if (match(TokenKind::LBrace)) {
            while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
                const bool field_public = match(TokenKind::Pub);
                const ast::Param field = parse_param();
                if (field_public) {
                    public_fields.push_back(field.name);
                }
                fields.push_back(field);
                match(TokenKind::Comma);
                match(TokenKind::Semicolon);
            }
            expect(TokenKind::RBrace, "expected '}' after struct fields");
        } else {
            expect(TokenKind::Semicolon, "expected ';' after struct declaration");
        }
        return ast::Item{ast::StructItem{std::string{name.lexeme}, std::nullopt,
                                         std::move(generics), std::move(fields),
                                         std::move(public_fields), is_public, false},
                         span};
    }
    if (match(TokenKind::Enum)) {
        const Token name = expect(TokenKind::Identifier, "expected enum name");
        std::unordered_map<std::string, std::string> ignored_bounds;
        auto generics = parse_generics(ignored_bounds);
        std::vector<std::string> variants;
        expect(TokenKind::LBrace, "expected '{' after enum name");
        while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
            const Token variant = expect(TokenKind::Identifier, "expected enum variant");
            std::string text{variant.lexeme};
            if (match(TokenKind::LParen)) {
                text += '(';
                while (!check(TokenKind::RParen) && !check(TokenKind::Eof)) {
                    text += parse_type_name();
                    if (!match(TokenKind::Comma)) {
                        break;
                    }
                    text += ", ";
                }
                expect(TokenKind::RParen, "expected ')' after variant fields");
                text += ')';
            }
            variants.push_back(std::move(text));
            match(TokenKind::Comma);
        }
        expect(TokenKind::RBrace, "expected '}' after enum variants");
        return ast::Item{ast::EnumItem{std::string{name.lexeme}, std::move(generics),
                                       std::move(variants), is_public},
                         span};
    }
    if (match(TokenKind::Trait)) {
        const Token name = expect(TokenKind::Identifier, "expected trait name");
        std::vector<ast::TraitMethod> methods;
        std::optional<std::string> associated_type;
        std::vector<std::pair<std::string, std::string>> constants;
        expect(TokenKind::LBrace, "expected '{' after trait name");
        while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
            if (match(TokenKind::TypeKw)) {
                const Token alias = expect(TokenKind::Identifier, "expected associated type name");
                if (match(TokenKind::Eq)) {
                    (void)parse_type_name();
                }
                associated_type = std::string{alias.lexeme};
                expect(TokenKind::Semicolon, "expected ';' after associated type");
                continue;
            }
            if (match(TokenKind::ConstKw)) {
                const Token constant = expect(TokenKind::Identifier, "expected constant name");
                expect(TokenKind::Colon, "expected ':' after constant name");
                const std::string type = parse_type_name();
                expect(TokenKind::Eq, "expected '=' after constant type");
                (void)parse_expr(0);
                expect(TokenKind::Semicolon, "expected ';' after constant");
                constants.emplace_back(std::string{constant.lexeme}, type);
                continue;
            }
            expect(TokenKind::Fn, "expected 'fn' in trait");
            const Token method = expect(TokenKind::Identifier, "expected method name");
            ast::TraitMethod signature;
            signature.name = std::string{method.lexeme};
            expect(TokenKind::LParen, "expected '(' after trait method name");
            while (!check(TokenKind::RParen) && !check(TokenKind::Eof)) {
                signature.parameters.push_back(parse_param());
                if (!match(TokenKind::Comma)) {
                    break;
                }
            }
            expect(TokenKind::RParen, "expected ')' after trait parameters");
            if (match(TokenKind::Arrow)) {
                signature.return_type = parse_type_name();
            }
            if (check(TokenKind::LBrace)) {
                signature.body = parse_block();
            } else {
                expect(TokenKind::Semicolon, "expected ';' after trait method signature");
            }
            methods.push_back(std::move(signature));
        }
        expect(TokenKind::RBrace, "expected '}' after trait methods");
        return ast::Item{ast::TraitItem{std::string{name.lexeme}, std::move(associated_type),
                                        std::move(constants), std::move(methods), is_public},
                         span};
    }
    if (match(TokenKind::Impl)) {
        const std::string first_name = parse_type_name();
        std::string target = first_name;
        std::optional<std::string> trait_name;
        if (match(TokenKind::For)) {
            trait_name = first_name;
            target = parse_type_name();
        }
        std::unordered_map<std::string, std::string> associated_types;
        std::vector<std::pair<std::string, ast::Expr>> constants;
        std::vector<ast::FnItem> methods;
        expect(TokenKind::LBrace, "expected '{' after impl target");
        while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
            if (match(TokenKind::TypeKw)) {
                const Token alias = expect(TokenKind::Identifier, "expected associated type name");
                expect(TokenKind::Eq, "expected '=' after associated type name");
                associated_types[std::string{alias.lexeme}] = parse_type_name();
                expect(TokenKind::Semicolon, "expected ';' after associated type");
                continue;
            }
            if (match(TokenKind::ConstKw)) {
                const Token constant = expect(TokenKind::Identifier, "expected constant name");
                expect(TokenKind::Colon, "expected ':' after constant name");
                (void)parse_type_name();
                expect(TokenKind::Eq, "expected '=' after constant type");
                constants.emplace_back(std::string{constant.lexeme}, parse_expr(0));
                expect(TokenKind::Semicolon, "expected ';' after constant");
                continue;
            }
            const bool method_public = match(TokenKind::Pub);
            const bool method_async = match(TokenKind::Async);
            if (!check(TokenKind::Fn)) {
                error("expected 'fn' in impl block");
                synchronize();
                continue;
            }
            methods.push_back(parse_function(method_public, method_async));
        }
        expect(TokenKind::RBrace, "expected '}' after impl methods");
        return ast::Item{ast::ImplItem{target, std::move(trait_name), std::nullopt,
                                       std::move(associated_types), std::move(constants),
                                       std::move(methods), is_public},
                         span};
    }
    if (match(TokenKind::UseKw)) {
        ast::UseItem use;
        use.path.push_back(std::string{expect(TokenKind::Identifier, "expected path").lexeme});
        while (match(TokenKind::DoubleColon)) {
            use.path.push_back(std::string{expect(TokenKind::Identifier, "expected path").lexeme});
        }
        if (match(TokenKind::As)) {
            use.alias = std::string{expect(TokenKind::Identifier, "expected alias").lexeme};
        }
        expect(TokenKind::Semicolon, "expected ';' after use");
        return ast::Item{std::move(use), span};
    }
    if (match(TokenKind::ImportKw)) {
        ast::ImportItem import;
        import.path.push_back(std::string{expect(TokenKind::Identifier, "expected path").lexeme});
        while (match(TokenKind::DoubleColon)) {
            import.path.push_back(std::string{expect(TokenKind::Identifier, "expected path").lexeme});
        }
        if (match(TokenKind::As)) {
            import.alias = std::string{expect(TokenKind::Identifier, "expected alias").lexeme};
        }
        expect(TokenKind::Semicolon, "expected ';' after import");
        return ast::Item{std::move(import), span};
    }
    if (match(TokenKind::FromKw)) {
        ast::FromItem from;
        from.path.push_back(std::string{expect(TokenKind::Identifier, "expected module").lexeme});
        while (match(TokenKind::DoubleColon)) {
            from.path.push_back(std::string{expect(TokenKind::Identifier, "expected module").lexeme});
        }
        expect(TokenKind::ImportKw, "expected 'import' after module path");
        from.name = std::string{expect(TokenKind::Identifier, "expected imported name").lexeme};
        if (match(TokenKind::As)) {
            from.alias = std::string{expect(TokenKind::Identifier, "expected alias").lexeme};
        }
        expect(TokenKind::Semicolon, "expected ';' after from-import");
        return ast::Item{std::move(from), span};
    }
    error("expected item (fn, struct, enum, trait or impl)");
    return std::nullopt;
}

ast::FnItem Parser::parse_function(bool is_public, bool is_async) {
    expect(TokenKind::Fn, "expected 'fn'");
    const Token name = expect(TokenKind::Identifier, "expected function name");
    std::unordered_map<std::string, std::string> bounds;
    auto generics = parse_generics(bounds);
    std::vector<ast::Param> parameters;
    expect(TokenKind::LParen, "expected '(' after function name");
    while (!check(TokenKind::RParen) && !check(TokenKind::Eof)) {
        parameters.push_back(parse_param());
        if (!match(TokenKind::Comma)) {
            break;
        }
    }
    expect(TokenKind::RParen, "expected ')' after parameters");
    std::optional<std::string> return_type;
    if (match(TokenKind::Arrow)) {
        return_type = parse_type_name();
    }
    return ast::FnItem{std::string{name.lexeme}, std::move(generics), std::move(bounds),
                       std::move(parameters), std::move(return_type), parse_block(),
                       is_async, is_public};
}

ast::Param Parser::parse_param() {
    bool is_reference = false;
    while (match(TokenKind::Amp)) {
        is_reference = true;
    }
    const bool is_mutable = match(TokenKind::Mut);
    (void)is_reference;
    if (!check(TokenKind::Identifier) && !check(TokenKind::SelfValue)) {
        error("expected parameter name");
        if (peek().kind != TokenKind::Eof) {
            ++position_;
        }
    }
    const Token name = tokens_[position_++];
    std::optional<std::string> type_name;
    if (match(TokenKind::Colon)) {
        type_name = parse_type_name();
    }
    return ast::Param{std::string{name.lexeme}, std::move(type_name), is_mutable, name.span};
}

std::vector<std::string> Parser::parse_generics(
    std::unordered_map<std::string, std::string>& bounds) {
    std::vector<std::string> parameters;
    if (!match(TokenKind::Lt)) {
        return parameters;
    }
    while (!check(TokenKind::Gt) && !check(TokenKind::Eof)) {
        const Token parameter = expect(TokenKind::Identifier, "expected generic parameter");
        parameters.emplace_back(parameter.lexeme);
        if (match(TokenKind::Colon)) {
            bounds[std::string{parameter.lexeme}] = parse_type_name();
        }
        if (!match(TokenKind::Comma)) {
            break;
        }
    }
    expect(TokenKind::Gt, "expected '>' after generic parameters");
    return parameters;
}

std::string Parser::parse_type_name() {
    if (match(TokenKind::LBracket)) {
        const std::string inner = parse_type_name();
        expect(TokenKind::RBracket, "expected ']' after array element type");
        return "[" + inner + "]";
    }
    if (check(TokenKind::Identifier) && peek().lexeme == "dyn") {
        ++position_;
        const Token trait = expect(TokenKind::Identifier, "expected trait name after dyn");
        return "dyn " + std::string{trait.lexeme};
    }
    if (!check(TokenKind::Identifier) && !check(TokenKind::SelfType)) {
        error("expected type name");
        return "Unit";
    }
    std::string result{tokens_[position_++].lexeme};
    while (match(TokenKind::DoubleColon)) {
        const Token segment = expect(TokenKind::Identifier, "expected path segment in type");
        result += "::";
        result += segment.lexeme;
    }
    if (match(TokenKind::Lt)) {
        result += '<';
        while (!check(TokenKind::Gt) && !check(TokenKind::Eof)) {
            result += parse_type_name();
            if (!match(TokenKind::Comma)) {
                break;
            }
            result += ", ";
        }
        expect(TokenKind::Gt, "expected '>' after type arguments");
        result += '>';
    }
    return result;
}

ast::Stmt Parser::parse_statement() {
    const Span span = peek().span;
    if (match(TokenKind::Let)) {
        const bool is_mutable = match(TokenKind::Mut);
        const Token name = expect(TokenKind::Identifier, "expected binding name");
        std::optional<std::string> type_name;
        if (match(TokenKind::Colon)) {
            type_name = parse_type_name();
        }
        std::optional<ast::Expr> initializer;
        if (match(TokenKind::Eq)) {
            initializer = parse_expr(0);
        }
        expect(TokenKind::Semicolon, "expected ';' after let statement");
        return ast::Stmt{ast::LetStmt{std::string{name.lexeme}, is_mutable,
                                      std::move(type_name), std::move(initializer)},
                         span};
    }
    if (match(TokenKind::Return)) {
        std::optional<ast::Expr> value;
        if (!check(TokenKind::Semicolon) && !check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
            value = parse_expr(0);
        }
        expect(TokenKind::Semicolon, "expected ';' after return statement");
        return ast::Stmt{ast::ReturnStmt{std::move(value)}, span};
    }
    if (match(TokenKind::Break)) {
        expect(TokenKind::Semicolon, "expected ';' after break");
        return ast::Stmt{ast::BreakStmt{}, span};
    }
    if (match(TokenKind::Continue)) {
        expect(TokenKind::Semicolon, "expected ';' after continue");
        return ast::Stmt{ast::ContinueStmt{}, span};
    }
    ast::Expr expression = parse_expr(0);
    const bool has_semicolon = match(TokenKind::Semicolon);
    return ast::Stmt{ast::ExprStmt{std::move(expression), has_semicolon}, span};
}

ast::BlockExpr Parser::parse_block() {
    expect(TokenKind::LBrace, "expected '{'");
    ast::BlockExpr block;
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
        block.statements.push_back(parse_statement());
    }
    expect(TokenKind::RBrace, "expected '}' after block");
    if (!block.statements.empty()) {
        auto& last = block.statements.back();
        auto* expression = std::get_if<ast::ExprStmt>(&last.node);
        if (expression != nullptr && !expression->has_semicolon) {
            block.tail = std::make_unique<ast::Expr>(std::move(expression->expression));
            block.statements.pop_back();
        }
    }
    return block;
}

} // namespace zephyr::parser
