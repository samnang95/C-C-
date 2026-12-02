#pragma once

#include "parser/Ast.hpp"
#include "runtime/Environment.hpp"
#include "runtime/Value.hpp"

#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace minilang {

// Tree-walking evaluator. State (global variables, functions) persists across run() calls,
// which is what lets the REPL build up a session line by line.
class Interpreter {
public:
    explicit Interpreter(std::ostream& out = std::cout, std::istream& in = std::cin);

    // Lexes, parses, and executes `source`. If the final top-level statement is an
    // expression, its value is returned (the REPL echoes it). Throws ScriptError.
    std::optional<Value> run(const std::string& source);

    // Executes statements in `scope`, restoring the previous scope afterwards (even on error).
    void executeBlock(const StmtList& statements, std::shared_ptr<Environment> scope);
    // Invokes any callable value with arity and recursion-depth checks.
    Value callFunction(const Value& callee, const std::vector<Value>& args, int line);

    // User-defined globals (built-ins excluded), sorted by name.
    std::vector<std::pair<std::string, Value>> userGlobals() const;
    bool isBuiltin(const std::string& name) const { return builtinNames_.count(name) > 0; }

    std::ostream& output() { return out_; }
    std::istream& input() { return in_; }

    static constexpr int kMaxCallDepth = 1000;

private:
    void execute(const Stmt& stmt);
    void executeFor(const ForStmt& stmt);

    Value evaluate(const Expr& expr);
    Value evaluateLiteral(const LiteralExpr& expr) const;
    Value evaluateUnary(const UnaryExpr& expr);
    Value evaluateBinary(const BinaryExpr& expr);
    Value evaluateLogical(const BinaryExpr& expr);
    Value evaluateCall(const CallExpr& expr);
    Value evaluateList(const ListExpr& expr);
    Value evaluateIndex(const IndexExpr& expr);
    Value evaluateIndexAssign(const IndexAssignExpr& expr);
    Value makeFunction(const FunctionExpr& expr);

    std::shared_ptr<Environment> globals_;
    std::shared_ptr<Environment> env_;
    std::unordered_set<std::string> builtinNames_;
    std::ostream& out_;
    std::istream& in_;
    int callDepth_ = 0;
};

} // namespace minilang
