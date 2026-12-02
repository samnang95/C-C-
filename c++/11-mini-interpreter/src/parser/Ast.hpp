#pragma once

#include "lexer/Token.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace minilang {

struct Expr;
struct Stmt;

// AST nodes are shared so that function bodies outlive the program that declared them
// (e.g. a closure defined on one REPL line and called on the next).
using ExprPtr = std::shared_ptr<Expr>;
using StmtPtr = std::shared_ptr<Stmt>;
using StmtList = std::vector<StmtPtr>;

// ---------------------------------------------------------------- Expressions

enum class ExprKind { Literal, Variable, Assign, Unary, Binary, Logical, Call, List, Index, IndexAssign, Function };

struct Expr {
    Expr(ExprKind kind, int line) : kind(kind), line(line) {}
    virtual ~Expr() = default;

    const ExprKind kind;
    const int line;
};

enum class LiteralKind { Nil, Boolean, Number, String };

struct LiteralExpr final : Expr {
    LiteralExpr(LiteralKind literalKind, int line) : Expr(ExprKind::Literal, line), literalKind(literalKind) {}

    LiteralKind literalKind;
    bool boolValue = false;
    double numberValue = 0.0;
    std::string stringValue;
};

struct VariableExpr final : Expr {
    VariableExpr(std::string name, int line) : Expr(ExprKind::Variable, line), name(std::move(name)) {}
    std::string name;
};

struct AssignExpr final : Expr {
    AssignExpr(std::string name, ExprPtr value, int line)
        : Expr(ExprKind::Assign, line), name(std::move(name)), value(std::move(value)) {}
    std::string name;
    ExprPtr value;
};

struct UnaryExpr final : Expr {
    UnaryExpr(TokenType op, ExprPtr right, int line) : Expr(ExprKind::Unary, line), op(op), right(std::move(right)) {}
    TokenType op;
    ExprPtr right;
};

// Used for both arithmetic/comparison (Binary) and short-circuit and/or (Logical).
struct BinaryExpr final : Expr {
    BinaryExpr(ExprKind kind, ExprPtr left, TokenType op, ExprPtr right, int line)
        : Expr(kind, line), left(std::move(left)), op(op), right(std::move(right)) {}
    ExprPtr left;
    TokenType op;
    ExprPtr right;
};

struct CallExpr final : Expr {
    CallExpr(ExprPtr callee, std::vector<ExprPtr> arguments, int line)
        : Expr(ExprKind::Call, line), callee(std::move(callee)), arguments(std::move(arguments)) {}
    ExprPtr callee;
    std::vector<ExprPtr> arguments;
};

struct ListExpr final : Expr {
    ListExpr(std::vector<ExprPtr> elements, int line) : Expr(ExprKind::List, line), elements(std::move(elements)) {}
    std::vector<ExprPtr> elements;
};

struct IndexExpr final : Expr {
    IndexExpr(ExprPtr object, ExprPtr index, int line)
        : Expr(ExprKind::Index, line), object(std::move(object)), index(std::move(index)) {}
    ExprPtr object;
    ExprPtr index;
};

struct IndexAssignExpr final : Expr {
    IndexAssignExpr(ExprPtr object, ExprPtr index, ExprPtr value, int line)
        : Expr(ExprKind::IndexAssign, line), object(std::move(object)), index(std::move(index)), value(std::move(value)) {}
    ExprPtr object;
    ExprPtr index;
    ExprPtr value;
};

struct FunctionExpr final : Expr {
    FunctionExpr(std::string name, std::vector<std::string> params, std::shared_ptr<StmtList> body, int line)
        : Expr(ExprKind::Function, line), name(std::move(name)), params(std::move(params)), body(std::move(body)) {}
    std::string name; // empty for anonymous functions
    std::vector<std::string> params;
    std::shared_ptr<StmtList> body;
};

// ---------------------------------------------------------------- Statements

enum class StmtKind { Expression, Let, Block, If, While, For, Function, Return, Break, Continue };

struct Stmt {
    Stmt(StmtKind kind, int line) : kind(kind), line(line) {}
    virtual ~Stmt() = default;

    const StmtKind kind;
    const int line;
};

struct ExpressionStmt final : Stmt {
    ExpressionStmt(ExprPtr expr, int line) : Stmt(StmtKind::Expression, line), expr(std::move(expr)) {}
    ExprPtr expr;
};

struct LetStmt final : Stmt {
    LetStmt(std::string name, ExprPtr initializer, int line)
        : Stmt(StmtKind::Let, line), name(std::move(name)), initializer(std::move(initializer)) {}
    std::string name;
    ExprPtr initializer; // may be null => nil
};

struct BlockStmt final : Stmt {
    BlockStmt(StmtList statements, int line) : Stmt(StmtKind::Block, line), statements(std::move(statements)) {}
    StmtList statements;
};

struct IfStmt final : Stmt {
    IfStmt(ExprPtr condition, StmtPtr thenBranch, StmtPtr elseBranch, int line)
        : Stmt(StmtKind::If, line), condition(std::move(condition)), thenBranch(std::move(thenBranch)),
          elseBranch(std::move(elseBranch)) {}
    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch; // may be null
};

struct WhileStmt final : Stmt {
    WhileStmt(ExprPtr condition, StmtPtr body, int line)
        : Stmt(StmtKind::While, line), condition(std::move(condition)), body(std::move(body)) {}
    ExprPtr condition;
    StmtPtr body;
};

struct ForStmt final : Stmt {
    ForStmt(StmtPtr initializer, ExprPtr condition, ExprPtr increment, StmtPtr body, int line)
        : Stmt(StmtKind::For, line), initializer(std::move(initializer)), condition(std::move(condition)),
          increment(std::move(increment)), body(std::move(body)) {}
    StmtPtr initializer; // may be null
    ExprPtr condition;   // may be null => true
    ExprPtr increment;   // may be null
    StmtPtr body;
};

struct FunctionStmt final : Stmt {
    FunctionStmt(std::shared_ptr<FunctionExpr> function, int line)
        : Stmt(StmtKind::Function, line), function(std::move(function)) {}
    std::shared_ptr<FunctionExpr> function;
};

struct ReturnStmt final : Stmt {
    ReturnStmt(ExprPtr value, int line) : Stmt(StmtKind::Return, line), value(std::move(value)) {}
    ExprPtr value; // may be null => nil
};

struct BreakStmt final : Stmt {
    explicit BreakStmt(int line) : Stmt(StmtKind::Break, line) {}
};

struct ContinueStmt final : Stmt {
    explicit ContinueStmt(int line) : Stmt(StmtKind::Continue, line) {}
};

// ---------------------------------------------------------------- Helpers

// Source spelling of an operator token, e.g. TokenType::LessEqual -> "<=".
std::string operatorSymbol(TokenType type);

// Debug rendering of an expression as an S-expression, e.g. "(+ 1 (* 2 3))".
std::string toSExpr(const Expr& expr);

} // namespace minilang
