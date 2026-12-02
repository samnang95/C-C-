#pragma once

#include "core/ScriptError.hpp"
#include "lexer/Token.hpp"
#include "parser/Ast.hpp"

#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

namespace minilang {

// Recursive-descent parser. Grammar (lowest to highest precedence):
//
//   program     -> declaration* EOF
//   declaration -> "fn" IDENT function | "let" IDENT ("=" expression)? ";" | statement
//   statement   -> if | while | for | return | break | continue | block | expression ";"
//   expression  -> assignment
//   assignment  -> (IDENT | call "[" expression "]") "=" assignment | or
//   or          -> and (("or" | "||") and)*
//   and         -> equality (("and" | "&&") equality)*
//   equality    -> comparison (("==" | "!=") comparison)*
//   comparison  -> term (("<" | "<=" | ">" | ">=") term)*
//   term        -> factor (("+" | "-") factor)*
//   factor      -> unary (("*" | "/" | "%") unary)*
//   unary       -> ("!" | "-") unary | call
//   call        -> primary ("(" args? ")" | "[" expression "]")*
//   primary     -> NUMBER | STRING | "true" | "false" | "nil" | IDENT
//                | "(" expression ")" | "[" (expression ("," expression)* ","?)? "]"
//                | "fn" "(" params? ")" block
//
// A ';' may be omitted before '}', at end of input, or right after a '}'.
class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    // Throws ScriptError(ErrorKind::Syntax) on the first error encountered.
    StmtList parse();

private:
    StmtPtr declaration();
    StmtPtr functionDeclaration();
    StmtPtr letDeclaration(bool inForHeader);
    StmtPtr statement();
    StmtPtr ifStatement();
    StmtPtr whileStatement();
    StmtPtr forStatement();
    StmtPtr returnStatement();
    StmtPtr loopControlStatement(TokenType type);
    StmtPtr expressionStatement(bool inForHeader);
    StmtList block();

    ExprPtr expression();
    ExprPtr assignment();
    ExprPtr logicOr();
    ExprPtr logicAnd();
    ExprPtr equality();
    ExprPtr comparison();
    ExprPtr term();
    ExprPtr factor();
    ExprPtr unary();
    ExprPtr call();
    ExprPtr finishCall(ExprPtr callee);
    ExprPtr primary();
    std::shared_ptr<FunctionExpr> functionRest(std::string name, int line);

    bool match(std::initializer_list<TokenType> types);
    bool check(TokenType type) const;
    bool checkNext(TokenType type) const;
    const Token& advance();
    const Token& peek() const;
    const Token& previous() const;
    bool isAtEnd() const;
    const Token& consume(TokenType type, const std::string& message);
    void consumeTerminator(const std::string& message);
    ScriptError error(const Token& token, const std::string& message) const;

    std::vector<Token> tokens_;
    std::size_t current_ = 0;
    int loopDepth_ = 0;
    int functionDepth_ = 0;
};

} // namespace minilang
