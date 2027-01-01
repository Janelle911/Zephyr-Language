// ============================================================================
// File: src/parser/expr.cpp
// Purpose: Pratt expression parser implementation
// ============================================================================

#include "parser.hpp"

#include <charconv>
#include <memory>
#include <string>

#include "../lexer/lexer.hpp"
#include "../support/format.hpp"

namespace zephyr::parser {
namespace {

using TokenKind = lexer::TokenKind;
using BinaryOp = ast::BinaryExpr::Op;
using UnaryOp = ast::UnaryExpr::Op;

[[nodiscard]] i32 precedence(TokenKind kind) {
    switch (kind) {
    case TokenKind::DotDot:
    case TokenKind::DotDotEq: return 1;
    case TokenKind::Eq:
    case TokenKind::PlusEq:
    case TokenKind::MinusEq:
    case TokenKind::StarEq:
    case TokenKind::SlashEq: return 1;
    case TokenKind::OrOr: return 2;
    case TokenKind::AndAnd: return 3;
    case TokenKind::EqEq:
    case TokenKind::NotEq: return 4;
    case TokenKind::Lt:
    case TokenKind::Gt:
    case TokenKind::LtEq:
    case TokenKind::GtEq: return 5;
    case TokenKind::Pipe: return 6;
    case TokenKind::Amp: return 7;
    case TokenKind::Shl:
    case TokenKind::Shr: return 8;
    case TokenKind::Plus:
    case TokenKind::Minus: return 9;
    case TokenKind::Star:
    case TokenKind::Slash:
    case TokenKind::Percent: return 10;
    default: return 0;
    }
}

[[nodiscard]] bool is_assignment(TokenKind kind) {
    return kind == TokenKind::Eq || kind == TokenKind::PlusEq || kind == TokenKind::MinusEq ||
           kind == TokenKind::StarEq || kind == TokenKind::SlashEq;
}

[[nodiscard]] std::optional<BinaryOp> binary_op(TokenKind kind) {
    switch (kind) {
    case TokenKind::Plus: return BinaryOp::Add;
    case TokenKind::Minus: return BinaryOp::Sub;
    case TokenKind::Star: return BinaryOp::Mul;
    case TokenKind::Slash: return BinaryOp::Div;
    case TokenKind::Percent: return BinaryOp::Mod;
    case TokenKind::EqEq: return BinaryOp::Eq;
    case TokenKind::NotEq: return BinaryOp::NotEq;
    case TokenKind::Lt: return BinaryOp::Lt;
    case TokenKind::Gt: return BinaryOp::Gt;
    case TokenKind::LtEq: return BinaryOp::LtEq;
    case TokenKind::GtEq: return BinaryOp::GtEq;
    case TokenKind::AndAnd: return BinaryOp::And;
    case TokenKind::OrOr: return BinaryOp::Or;
    case TokenKind::Shl: return BinaryOp::Shl;
    case TokenKind::Shr: return BinaryOp::Shr;
    case TokenKind::Eq: return BinaryOp::Assign;
    case TokenKind::PlusEq: return BinaryOp::AddAssign;
    case TokenKind::MinusEq: return BinaryOp::SubAssign;
    case TokenKind::StarEq: return BinaryOp::MulAssign;
    case TokenKind::SlashEq: return BinaryOp::DivAssign;
    default: return std::nullopt;
    }
}

[[nodiscard]] u32 digit_value(char character) {
    if (character >= '0' && character <= '9') return static_cast<u32>(character - '0');
    if (character >= 'a' && character <= 'f') return static_cast<u32>(character - 'a') + 10U;
    if (character >= 'A' && character <= 'F') return static_cast<u32>(character - 'A') + 10U;
    return 0U;
}

[[nodiscard]] u64 parse_integer(std::string_view text) {
    u32 base = 10U;
    usize begin = 0;
    if (text.size() > 2U && text[0] == '0') {
        if (text[1] == 'x' || text[1] == 'X') {
            base = 16U;
            begin = 2U;
        } else if (text[1] == 'b' || text[1] == 'B') {
            base = 2U;
            begin = 2U;
        } else if (text[1] == 'o' || text[1] == 'O') {
            base = 8U;
            begin = 2U;
        }
    }
    u64 value = 0;
    for (usize index = begin; index < text.size(); ++index) {
        if (text[index] == '_') {
            continue;
        }
        value = value * static_cast<u64>(base) + static_cast<u64>(digit_value(text[index]));
    }
    return value;
}

[[nodiscard]] f64 parse_float(std::string_view text) {
    std::string cleaned;
    cleaned.reserve(text.size());
    for (const char character : text) {
        if (character != '_') {
            cleaned += character;
        }
    }
    f64 value = 0.0;
    const char* begin = cleaned.data();
    const char* end = begin + cleaned.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{}) {
        return 0.0;
    }
    return value;
}

} // namespace

ast::Expr Parser::make_expr(ast::ExprNode node, Span span) {
    return ast::Expr{next_id_++, std::move(node), span};
}

ast::Expr Parser::parse_expr(i32 min_precedence) {
    ast::Expr lhs = parse_postfix(parse_prefix());
    while (true) {
        const TokenKind kind = peek().kind;
        const i32 current = precedence(kind);
        if (current == 0 || current < min_precedence) {
            break;
        }
        const Token operation = tokens_[position_++];
        const i32 rhs_precedence = is_assignment(kind) ? current : current + 1;
        ast::Expr rhs = parse_expr(rhs_precedence);
        if (kind == TokenKind::DotDot || kind == TokenKind::DotDotEq) {
            lhs = make_expr(ast::RangeExpr{std::make_unique<ast::Expr>(std::move(lhs)),
                                           std::make_unique<ast::Expr>(std::move(rhs)),
                                           kind == TokenKind::DotDotEq},
                            operation.span);
            continue;
        }
        const auto mapped = binary_op(kind);
        if (!mapped.has_value()) {
            error(zephyr::format("unsupported operator '{}'", operation.lexeme));
            continue;
        }
        lhs = make_expr(ast::BinaryExpr{*mapped, std::make_unique<ast::Expr>(std::move(lhs)),
                                        std::make_unique<ast::Expr>(std::move(rhs))},
                        operation.span);
    }
    return lhs;
}

ast::Expr Parser::parse_prefix() {
    const Token token = tokens_[position_++];
    const Span span = token.span;
    switch (token.kind) {
    case TokenKind::Integer:
        return make_expr(ast::IntLiteral{parse_integer(token.lexeme)}, span);
    case TokenKind::Float:
        return make_expr(ast::FloatLiteral{parse_float(token.lexeme)}, span);
    case TokenKind::String:
        return make_expr(ast::StringLiteral{lexer::unescape(token.lexeme)}, span);
    case TokenKind::Char:
        return make_expr(ast::CharLiteral{lexer::unescape_char(token.lexeme)}, span);
    case TokenKind::True:
        return make_expr(ast::BoolLiteral{true}, span);
    case TokenKind::False:
        return make_expr(ast::BoolLiteral{false}, span);
    case TokenKind::Minus:
        return make_expr(ast::UnaryExpr{UnaryOp::Neg,
                                        std::make_unique<ast::Expr>(parse_expr(11))},
                         span);
    case TokenKind::Bang:
        return make_expr(ast::UnaryExpr{UnaryOp::Not,
                                        std::make_unique<ast::Expr>(parse_expr(11))},
                         span);
    case TokenKind::Star:
        return make_expr(ast::UnaryExpr{UnaryOp::Deref,
                                        std::make_unique<ast::Expr>(parse_expr(11))},
                         span);
    case TokenKind::Amp:
        return make_expr(ast::UnaryExpr{UnaryOp::Ref,
                                        std::make_unique<ast::Expr>(parse_expr(11))},
                         span);
    case TokenKind::LParen: {
        if (match(TokenKind::RParen)) {
            return make_expr(ast::TupleExpr{}, span);
        }
        ast::Expr first = parse_expr(0);
        if (!match(TokenKind::Comma)) {
            expect(TokenKind::RParen, "expected ')' after expression");
            return first;
        }
        std::vector<ast::Expr> elements;
        elements.push_back(std::move(first));
        while (!check(TokenKind::RParen) && !check(TokenKind::Eof)) {
            elements.push_back(parse_expr(0));
            if (!match(TokenKind::Comma)) {
                break;
            }
        }
        expect(TokenKind::RParen, "expected ')' after tuple");
        return make_expr(ast::TupleExpr{std::move(elements)}, span);
    }
    case TokenKind::LBracket: {
        std::vector<ast::Expr> elements;
        while (!check(TokenKind::RBracket) && !check(TokenKind::Eof)) {
            elements.push_back(parse_expr(0));
            if (!match(TokenKind::Comma)) {
                break;
            }
        }
        expect(TokenKind::RBracket, "expected ']' after array literal");
        return make_expr(ast::ArrayExpr{std::move(elements)}, span);
    }
    case TokenKind::LBrace: {
        --position_;
        return make_expr(parse_block(), span);
    }
    case TokenKind::If:
        --position_;
        return parse_if();
    case TokenKind::While:
        --position_;
        return parse_while();
    case TokenKind::Loop:
        --position_;
        return parse_loop();
    case TokenKind::For:
        --position_;
        return parse_for();
    case TokenKind::SelfValue:
        return make_expr(ast::Identifier{"self"}, span);
    case TokenKind::Match:
        --position_;
        return parse_match();
    case TokenKind::Pipe:
        --position_;
        return parse_closure();
    case TokenKind::Identifier: {
        const bool type_like = !token.lexeme.empty() && token.lexeme[0] >= 'A' &&
                               token.lexeme[0] <= 'Z';
        if (type_like && check(TokenKind::LBrace)) {
            ast::StructLiteral literal;
            literal.name = std::string{token.lexeme};
            expect(TokenKind::LBrace, "expected '{' after struct name");
            while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
                const Token field = expect(TokenKind::Identifier, "expected field name");
                expect(TokenKind::Colon, "expected ':' after field name");
                literal.fields.emplace_back(std::string{field.lexeme}, parse_expr(0));
                match(TokenKind::Comma);
            }
            expect(TokenKind::RBrace, "expected '}' after struct fields");
            return make_expr(std::move(literal), span);
        }
        if (match(TokenKind::DoubleColon)) {
            std::vector<std::string> segments{std::string{token.lexeme}};
            while (true) {
                const Token segment = expect(TokenKind::Identifier, "expected path segment");
                segments.emplace_back(segment.lexeme);
                if (!match(TokenKind::DoubleColon)) {
                    break;
                }
            }
            return make_expr(ast::PathExpr{std::move(segments)}, span);
        }
        return make_expr(ast::Identifier{std::string{token.lexeme}}, span);
    }
    default:
        error(zephyr::format("expected expression, found '{}'", token.lexeme));
        return make_expr(ast::IntLiteral{0U}, span);
    }
}

ast::Expr Parser::parse_postfix(ast::Expr expression) {
    while (true) {
        if (match(TokenKind::LParen)) {
            std::vector<ast::Expr> arguments;
            while (!check(TokenKind::RParen) && !check(TokenKind::Eof)) {
                arguments.push_back(parse_expr(0));
                if (!match(TokenKind::Comma)) {
                    break;
                }
            }
            const Token closing = expect(TokenKind::RParen, "expected ')' after arguments");
            expression = make_expr(
                ast::CallExpr{std::make_unique<ast::Expr>(std::move(expression)),
                              std::move(arguments)},
                closing.span);
        } else if (match(TokenKind::LBracket)) {
            ast::Expr index = parse_expr(0);
            const Token closing = expect(TokenKind::RBracket, "expected ']' after index");
            expression = make_expr(ast::IndexExpr{std::make_unique<ast::Expr>(std::move(expression)),
                                                  std::make_unique<ast::Expr>(std::move(index))},
                                   closing.span);
        } else if (match(TokenKind::Dot)) {
            if (match(TokenKind::Await)) {
                const Span await_span = tokens_[position_ - 1U].span;
                expression = make_expr(
                    ast::AwaitExpr{std::make_unique<ast::Expr>(std::move(expression))}, await_span);
            } else {
                const Token field = expect(TokenKind::Identifier, "expected field name after '.'");
                expression = make_expr(
                    ast::FieldExpr{std::make_unique<ast::Expr>(std::move(expression)),
                                   std::string{field.lexeme}},
                    field.span);
            }
        } else if (match(TokenKind::As)) {
            const std::string target = parse_type_name();
            const Span current_span = expression.span;
            expression = make_expr(ast::CastExpr{
                                       std::make_unique<ast::Expr>(std::move(expression)), target},
                                   current_span);
        } else if (match(TokenKind::Await)) {
            expression = make_expr(
                ast::AwaitExpr{std::make_unique<ast::Expr>(std::move(expression))},
                tokens_[position_ - 1U].span);
        } else {
            break;
        }
    }
    return expression;
}

ast::Expr Parser::parse_if() {
    const Token keyword = expect(TokenKind::If, "expected 'if'");
    if (match(TokenKind::Let)) {
        ast::Pattern let_pattern = parse_pattern();
        expect(TokenKind::Eq, "expected '=' after if-let pattern");
        ast::Expr scrutinee = parse_expr(0);
        ast::MatchExpr lowered;
        lowered.scrutinee = std::make_unique<ast::Expr>(std::move(scrutinee));
        std::optional<ast::BlockExpr> else_branch;
        if (match(TokenKind::Else)) {
            else_branch = parse_block();
        }
        auto make_arm = [&](ast::Pattern pattern, ast::BlockExpr body) {
            ast::Expr arm_body;
            arm_body.node = std::move(body);
            arm_body.span = keyword.span;
            return ast::MatchArm{std::move(pattern), std::move(arm_body), std::nullopt};
        };
        lowered.arms.push_back(make_arm(std::move(let_pattern), parse_block()));
        if (else_branch.has_value()) {
            lowered.arms.push_back(
                make_arm(ast::Pattern{ast::WildcardPattern{}, keyword.span},
                         std::move(*else_branch)));
        } else {
            lowered.arms.push_back(make_arm(ast::Pattern{ast::WildcardPattern{}, keyword.span},
                                            ast::BlockExpr{}));
        }
        return make_expr(std::move(lowered), keyword.span);
    }
    ast::Expr condition = parse_expr(0);
    ast::BlockExpr then_branch = parse_block();
    std::optional<ast::BlockExpr> else_branch;
    if (match(TokenKind::Else)) {
        if (check(TokenKind::If)) {
            ast::Expr nested = parse_if();
            const Span nested_span = nested.span;
            ast::BlockExpr wrapper;
            wrapper.statements.push_back(
                ast::Stmt{ast::ExprStmt{std::move(nested), false}, nested_span});
            else_branch = std::move(wrapper);
        } else {
            else_branch = parse_block();
        }
    }
    return make_expr(ast::IfExpr{std::make_unique<ast::Expr>(std::move(condition)),
                                 std::move(then_branch), std::move(else_branch)},
                     keyword.span);
}

ast::Expr Parser::parse_while() {
    const Token keyword = expect(TokenKind::While, "expected 'while'");
    ast::Expr condition = parse_expr(0);
    ast::BlockExpr body = parse_block();
    return make_expr(ast::WhileExpr{std::make_unique<ast::Expr>(std::move(condition)),
                                    std::move(body)},
                     keyword.span);
}

ast::Expr Parser::parse_loop() {
    const Token keyword = expect(TokenKind::Loop, "expected 'loop'");
    return make_expr(ast::LoopExpr{parse_block()}, keyword.span);
}

ast::Expr Parser::parse_match() {
    const Token keyword = expect(TokenKind::Match, "expected 'match'");
    ast::Expr scrutinee = parse_expr(0);
    expect(TokenKind::LBrace, "expected '{' after match scrutinee");
    std::vector<ast::MatchArm> arms;
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof)) {
        ast::Pattern arm_pattern = parse_pattern();
        std::optional<ast::Expr> guard;
        if (match(TokenKind::If)) {
            guard = parse_expr(0);
        }
        expect(TokenKind::FatArrow, "expected '=>' after pattern");
        ast::Expr body = parse_expr(0);
        arms.push_back(ast::MatchArm{std::move(arm_pattern), std::move(body), std::move(guard)});
        match(TokenKind::Comma);
    }
    expect(TokenKind::RBrace, "expected '}' after match arms");
    return make_expr(ast::MatchExpr{std::make_unique<ast::Expr>(std::move(scrutinee)),
                                    std::move(arms)},
                     keyword.span);
}

ast::Expr Parser::parse_for() {
    const Token keyword = expect(TokenKind::For, "expected 'for'");
    const Token name = expect(TokenKind::Identifier, "expected loop variable");
    expect(TokenKind::In, "expected 'in' after loop variable");
    ast::Expr range = parse_expr(0);
    return make_expr(ast::ForExpr{std::string{name.lexeme},
                                  std::make_unique<ast::Expr>(std::move(range)),
                                  parse_block()},
                     keyword.span);
}

ast::Expr Parser::parse_closure() {
    const Token start = expect(TokenKind::Pipe, "expected '|'");
    std::vector<std::string> parameters;
    while (!check(TokenKind::Pipe) && !check(TokenKind::Eof)) {
        const Token parameter = expect(TokenKind::Identifier, "expected closure parameter");
        parameters.emplace_back(parameter.lexeme);
        if (!match(TokenKind::Comma)) {
            break;
        }
    }
    expect(TokenKind::Pipe, "expected '|' after closure parameters");
    ast::Expr body = parse_expr(0);
    return make_expr(ast::ClosureExpr{std::move(parameters),
                                      std::make_unique<ast::Expr>(std::move(body))},
                     start.span);
}

ast::Pattern Parser::parse_pattern() {
    const Token token = tokens_[position_++];
    switch (token.kind) {
    case TokenKind::Underscore:
        return ast::Pattern{ast::WildcardPattern{}, token.span};
    case TokenKind::Integer:
        return ast::Pattern{ast::LiteralPattern{parse_integer(token.lexeme)}, token.span};
    case TokenKind::True:
        return ast::Pattern{ast::LiteralPattern{1U}, token.span};
    case TokenKind::False:
        return ast::Pattern{ast::LiteralPattern{0U}, token.span};
    case TokenKind::Identifier: {
        std::string name{token.lexeme};
        if (match(TokenKind::LParen)) {
            std::vector<std::string> bindings;
            while (!check(TokenKind::RParen) && !check(TokenKind::Eof)) {
                const Token binding = expect(TokenKind::Identifier, "expected binding name");
                bindings.emplace_back(binding.lexeme);
                if (!match(TokenKind::Comma)) {
                    break;
                }
            }
            expect(TokenKind::RParen, "expected ')' after variant bindings");
            return ast::Pattern{ast::VariantPattern{std::move(name), std::move(bindings)},
                                token.span};
        }
        const bool variant_like = !name.empty() && name[0] >= 'A' && name[0] <= 'Z';
        if (variant_like) {
            return ast::Pattern{ast::VariantPattern{std::move(name), {}}, token.span};
        }
        return ast::Pattern{ast::BindingPattern{std::move(name)}, token.span};
    }
    default:
        error(zephyr::format("expected pattern, found '{}'", token.lexeme));
        return ast::Pattern{ast::WildcardPattern{}, token.span};
    }
}

} // namespace zephyr::parser
