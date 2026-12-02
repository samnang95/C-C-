#include "parser/Parser.hpp"

#include <algorithm>
#include <utility>

namespace minilang {

namespace {
constexpr std::size_t kMaxArguments = 255;
} // namespace

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {
    if (tokens_.empty() || tokens_.back().type != TokenType::EndOfFile) {
        Token eof;
        eof.line = tokens_.empty() ? 1 : tokens_.back().line;
        tokens_.push_back(eof);
    }
}

StmtList Parser::parse() {
    StmtList program;
    while (!isAtEnd()) {
        program.push_back(declaration());
    }
    return program;
}

// ---------------------------------------------------------------- Statements

StmtPtr Parser::declaration() {
    // "fn name(...)" declares; a bare "fn(...)" is an anonymous function expression.
    if (check(TokenType::Fn) && checkNext(TokenType::Identifier)) {
        advance();
        return functionDeclaration();
    }
    if (match({TokenType::Let})) {
        return letDeclaration(false);
    }
    return statement();
}

StmtPtr Parser::functionDeclaration() {
    const Token& name = consume(TokenType::Identifier, "Expected function name");
    return std::make_shared<FunctionStmt>(functionRest(name.lexeme, name.line), name.line);
}

StmtPtr Parser::letDeclaration(bool inForHeader) {
    const Token& name = consume(TokenType::Identifier, "Expected variable name after 'let'");
    ExprPtr initializer;
    if (match({TokenType::Equal})) {
        initializer = expression();
    }
    if (inForHeader) {
        consume(TokenType::Semicolon, "Expected ';' after loop initializer");
    } else {
        consumeTerminator("Expected ';' after variable declaration");
    }
    return std::make_shared<LetStmt>(name.lexeme, std::move(initializer), name.line);
}

StmtPtr Parser::statement() {
    if (match({TokenType::If})) return ifStatement();
    if (match({TokenType::While})) return whileStatement();
    if (match({TokenType::For})) return forStatement();
    if (match({TokenType::Return})) return returnStatement();
    if (match({TokenType::Break})) return loopControlStatement(TokenType::Break);
    if (match({TokenType::Continue})) return loopControlStatement(TokenType::Continue);
    if (match({TokenType::LeftBrace})) {
        const int line = previous().line;
        return std::make_shared<BlockStmt>(block(), line);
    }
    return expressionStatement(false);
}

StmtPtr Parser::ifStatement() {
    const int line = previous().line;
    consume(TokenType::LeftParen, "Expected '(' after 'if'");
    ExprPtr condition = expression();
    consume(TokenType::RightParen, "Expected ')' after if condition");
    StmtPtr thenBranch = statement();
    StmtPtr elseBranch;
    if (match({TokenType::Else})) {
        elseBranch = statement();
    }
    return std::make_shared<IfStmt>(std::move(condition), std::move(thenBranch), std::move(elseBranch), line);
}

StmtPtr Parser::whileStatement() {
    const int line = previous().line;
    consume(TokenType::LeftParen, "Expected '(' after 'while'");
    ExprPtr condition = expression();
    consume(TokenType::RightParen, "Expected ')' after while condition");
    ++loopDepth_;
    StmtPtr body = statement();
    --loopDepth_;
    return std::make_shared<WhileStmt>(std::move(condition), std::move(body), line);
}

StmtPtr Parser::forStatement() {
    const int line = previous().line;
    consume(TokenType::LeftParen, "Expected '(' after 'for'");

    StmtPtr initializer;
    if (match({TokenType::Semicolon})) {
        // no initializer
    } else if (match({TokenType::Let})) {
        initializer = letDeclaration(true);
    } else {
        initializer = expressionStatement(true);
    }

    ExprPtr condition;
    if (!check(TokenType::Semicolon)) {
        condition = expression();
    }
    consume(TokenType::Semicolon, "Expected ';' after loop condition");

    ExprPtr increment;
    if (!check(TokenType::RightParen)) {
        increment = expression();
    }
    consume(TokenType::RightParen, "Expected ')' after for clauses");

    ++loopDepth_;
    StmtPtr body = statement();
    --loopDepth_;
    return std::make_shared<ForStmt>(std::move(initializer), std::move(condition), std::move(increment),
                                     std::move(body), line);
}

StmtPtr Parser::returnStatement() {
    const Token& keyword = previous();
    if (functionDepth_ == 0) {
        throw error(keyword, "'return' outside of a function");
    }
    ExprPtr value;
    if (!check(TokenType::Semicolon) && !check(TokenType::RightBrace) && !isAtEnd()) {
        value = expression();
    }
    consumeTerminator("Expected ';' after return value");
    return std::make_shared<ReturnStmt>(std::move(value), keyword.line);
}

StmtPtr Parser::loopControlStatement(TokenType type) {
    const Token& keyword = previous();
    if (loopDepth_ == 0) {
        throw error(keyword, "'" + keyword.lexeme + "' outside of a loop");
    }
    consumeTerminator("Expected ';' after '" + keyword.lexeme + "'");
    if (type == TokenType::Break) {
        return std::make_shared<BreakStmt>(keyword.line);
    }
    return std::make_shared<ContinueStmt>(keyword.line);
}

StmtPtr Parser::expressionStatement(bool inForHeader) {
    const int line = peek().line;
    ExprPtr expr = expression();
    if (inForHeader) {
        consume(TokenType::Semicolon, "Expected ';' after loop initializer");
    } else {
        consumeTerminator("Expected ';' after expression");
    }
    return std::make_shared<ExpressionStmt>(std::move(expr), line);
}

StmtList Parser::block() {
    StmtList statements;
    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        statements.push_back(declaration());
    }
    consume(TokenType::RightBrace, "Expected '}' after block");
    return statements;
}

// ---------------------------------------------------------------- Expressions

ExprPtr Parser::expression() { return assignment(); }

ExprPtr Parser::assignment() {
    ExprPtr target = logicOr();
    if (!match({TokenType::Equal})) {
        return target;
    }

    const Token& equals = previous();
    ExprPtr value = assignment(); // right-associative

    if (target->kind == ExprKind::Variable) {
        const auto& variable = static_cast<const VariableExpr&>(*target);
        return std::make_shared<AssignExpr>(variable.name, std::move(value), equals.line);
    }
    if (target->kind == ExprKind::Index) {
        const auto& index = static_cast<const IndexExpr&>(*target);
        return std::make_shared<IndexAssignExpr>(index.object, index.index, std::move(value), equals.line);
    }
    throw error(equals, "Invalid assignment target");
}

ExprPtr Parser::logicOr() {
    ExprPtr expr = logicAnd();
    while (match({TokenType::Or})) {
        const int line = previous().line;
        expr = std::make_shared<BinaryExpr>(ExprKind::Logical, std::move(expr), TokenType::Or, logicAnd(), line);
    }
    return expr;
}

ExprPtr Parser::logicAnd() {
    ExprPtr expr = equality();
    while (match({TokenType::And})) {
        const int line = previous().line;
        expr = std::make_shared<BinaryExpr>(ExprKind::Logical, std::move(expr), TokenType::And, equality(), line);
    }
    return expr;
}

ExprPtr Parser::equality() {
    ExprPtr expr = comparison();
    while (match({TokenType::EqualEqual, TokenType::BangEqual})) {
        const Token& op = previous();
        expr = std::make_shared<BinaryExpr>(ExprKind::Binary, std::move(expr), op.type, comparison(), op.line);
    }
    return expr;
}

ExprPtr Parser::comparison() {
    ExprPtr expr = term();
    while (match({TokenType::Less, TokenType::LessEqual, TokenType::Greater, TokenType::GreaterEqual})) {
        const Token& op = previous();
        expr = std::make_shared<BinaryExpr>(ExprKind::Binary, std::move(expr), op.type, term(), op.line);
    }
    return expr;
}

ExprPtr Parser::term() {
    ExprPtr expr = factor();
    while (match({TokenType::Plus, TokenType::Minus})) {
        const Token& op = previous();
        expr = std::make_shared<BinaryExpr>(ExprKind::Binary, std::move(expr), op.type, factor(), op.line);
    }
    return expr;
}

ExprPtr Parser::factor() {
    ExprPtr expr = unary();
    while (match({TokenType::Star, TokenType::Slash, TokenType::Percent})) {
        const Token& op = previous();
        expr = std::make_shared<BinaryExpr>(ExprKind::Binary, std::move(expr), op.type, unary(), op.line);
    }
    return expr;
}

ExprPtr Parser::unary() {
    if (match({TokenType::Bang, TokenType::Minus})) {
        const Token& op = previous();
        return std::make_shared<UnaryExpr>(op.type, unary(), op.line);
    }
    return call();
}

ExprPtr Parser::call() {
    ExprPtr expr = primary();
    for (;;) {
        if (match({TokenType::LeftParen})) {
            expr = finishCall(std::move(expr));
        } else if (match({TokenType::LeftBracket})) {
            const int line = previous().line;
            ExprPtr index = expression();
            consume(TokenType::RightBracket, "Expected ']' after index");
            expr = std::make_shared<IndexExpr>(std::move(expr), std::move(index), line);
        } else {
            return expr;
        }
    }
}

ExprPtr Parser::finishCall(ExprPtr callee) {
    const int line = previous().line;
    std::vector<ExprPtr> arguments;
    if (!check(TokenType::RightParen)) {
        do {
            if (arguments.size() >= kMaxArguments) {
                throw error(peek(), "Too many arguments (max 255)");
            }
            arguments.push_back(expression());
        } while (match({TokenType::Comma}));
    }
    consume(TokenType::RightParen, "Expected ')' after arguments");
    return std::make_shared<CallExpr>(std::move(callee), std::move(arguments), line);
}

ExprPtr Parser::primary() {
    const int line = peek().line;

    if (match({TokenType::Nil})) {
        return std::make_shared<LiteralExpr>(LiteralKind::Nil, line);
    }
    if (match({TokenType::True, TokenType::False})) {
        auto literal = std::make_shared<LiteralExpr>(LiteralKind::Boolean, line);
        literal->boolValue = previous().type == TokenType::True;
        return literal;
    }
    if (match({TokenType::Number})) {
        auto literal = std::make_shared<LiteralExpr>(LiteralKind::Number, line);
        literal->numberValue = previous().numberValue;
        return literal;
    }
    if (match({TokenType::String})) {
        auto literal = std::make_shared<LiteralExpr>(LiteralKind::String, line);
        literal->stringValue = previous().stringValue;
        return literal;
    }
    if (match({TokenType::Identifier})) {
        return std::make_shared<VariableExpr>(previous().lexeme, line);
    }
    if (match({TokenType::LeftParen})) {
        ExprPtr expr = expression();
        consume(TokenType::RightParen, "Expected ')' after expression");
        return expr;
    }
    if (match({TokenType::LeftBracket})) {
        std::vector<ExprPtr> elements;
        while (!check(TokenType::RightBracket)) {
            elements.push_back(expression());
            if (!match({TokenType::Comma})) {
                break;
            }
        }
        consume(TokenType::RightBracket, "Expected ']' after list elements");
        return std::make_shared<ListExpr>(std::move(elements), line);
    }
    if (match({TokenType::Fn})) {
        return functionRest("", line);
    }
    throw error(peek(), "Expected expression");
}

std::shared_ptr<FunctionExpr> Parser::functionRest(std::string name, int line) {
    consume(TokenType::LeftParen, "Expected '(' to start parameter list");
    std::vector<std::string> params;
    if (!check(TokenType::RightParen)) {
        do {
            if (params.size() >= kMaxArguments) {
                throw error(peek(), "Too many parameters (max 255)");
            }
            const Token& param = consume(TokenType::Identifier, "Expected parameter name");
            if (std::find(params.begin(), params.end(), param.lexeme) != params.end()) {
                throw error(param, "Duplicate parameter '" + param.lexeme + "'");
            }
            params.push_back(param.lexeme);
        } while (match({TokenType::Comma}));
    }
    consume(TokenType::RightParen, "Expected ')' after parameters");
    consume(TokenType::LeftBrace, "Expected '{' before function body");

    // break/continue may not cross a function boundary.
    const int savedLoopDepth = loopDepth_;
    loopDepth_ = 0;
    ++functionDepth_;
    auto body = std::make_shared<StmtList>(block());
    --functionDepth_;
    loopDepth_ = savedLoopDepth;

    return std::make_shared<FunctionExpr>(std::move(name), std::move(params), std::move(body), line);
}

// ---------------------------------------------------------------- Token helpers

bool Parser::match(std::initializer_list<TokenType> types) {
    for (const TokenType type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

bool Parser::check(TokenType type) const { return peek().type == type; }

bool Parser::checkNext(TokenType type) const {
    return current_ + 1 < tokens_.size() && tokens_[current_ + 1].type == type;
}

const Token& Parser::advance() {
    if (!isAtEnd()) {
        ++current_;
    }
    return previous();
}

const Token& Parser::peek() const { return tokens_[current_]; }

const Token& Parser::previous() const { return tokens_[current_ == 0 ? 0 : current_ - 1]; }

bool Parser::isAtEnd() const { return peek().type == TokenType::EndOfFile; }

const Token& Parser::consume(TokenType type, const std::string& message) {
    if (check(type)) {
        return advance();
    }
    throw error(peek(), message);
}

void Parser::consumeTerminator(const std::string& message) {
    if (match({TokenType::Semicolon})) {
        return;
    }
    if (check(TokenType::RightBrace) || isAtEnd() || previous().type == TokenType::RightBrace) {
        return;
    }
    throw error(peek(), message);
}

ScriptError Parser::error(const Token& token, const std::string& message) const {
    const std::string where = token.type == TokenType::EndOfFile ? "at end of input" : "at '" + token.lexeme + "'";
    return ScriptError(ErrorKind::Syntax, token.line, message + " " + where);
}

} // namespace minilang
