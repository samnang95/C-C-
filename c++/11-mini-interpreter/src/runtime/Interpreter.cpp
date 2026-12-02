#include "runtime/Interpreter.hpp"

#include "core/ScriptError.hpp"
#include "lexer/Lexer.hpp"
#include "parser/Parser.hpp"
#include "runtime/Builtins.hpp"
#include "runtime/Callables.hpp"
#include "runtime/Signals.hpp"

#include <algorithm>
#include <cmath>

namespace minilang {

namespace {

[[noreturn]] void runtimeError(int line, const std::string& message) {
    throw ScriptError(ErrorKind::Runtime, line, message);
}

void requireNumbers(const Value& lhs, const Value& rhs, TokenType op, int line) {
    if (!lhs.isNumber() || !rhs.isNumber()) {
        runtimeError(line, "Operands of '" + operatorSymbol(op) + "' must be numbers, got " + lhs.typeName() +
                               " and " + rhs.typeName());
    }
}

std::size_t resolveIndex(const Value& index, std::size_t size, int line) {
    if (!index.isNumber()) {
        runtimeError(line, "Index must be a number, got " + index.typeName());
    }
    const double raw = index.asNumber();
    if (std::floor(raw) != raw) {
        runtimeError(line, "Index must be an integer, got " + formatNumber(raw));
    }
    const double resolved = raw < 0 ? raw + static_cast<double>(size) : raw; // negative indexes count from the end
    if (resolved < 0 || resolved >= static_cast<double>(size)) {
        runtimeError(line, "Index " + formatNumber(raw) + " out of range for length " + std::to_string(size));
    }
    return static_cast<std::size_t>(resolved);
}

// Swaps in a scope for the lifetime of the guard and restores the previous one afterwards.
class ScopeGuard {
public:
    ScopeGuard(std::shared_ptr<Environment>& slot, std::shared_ptr<Environment> next)
        : slot_(slot), saved_(std::move(slot)) {
        slot_ = std::move(next);
    }
    ~ScopeGuard() { slot_ = std::move(saved_); }
    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;

private:
    std::shared_ptr<Environment>& slot_;
    std::shared_ptr<Environment> saved_;
};

class DepthGuard {
public:
    explicit DepthGuard(int& depth) : depth_(depth) { ++depth_; }
    ~DepthGuard() { --depth_; }
    DepthGuard(const DepthGuard&) = delete;
    DepthGuard& operator=(const DepthGuard&) = delete;

private:
    int& depth_;
};

} // namespace

Interpreter::Interpreter(std::ostream& out, std::istream& in)
    : globals_(std::make_shared<Environment>()), env_(globals_), out_(out), in_(in) {
    installBuiltins(*globals_, builtinNames_);
}

std::optional<Value> Interpreter::run(const std::string& source) {
    Lexer lexer(source);
    Parser parser(lexer.scanTokens());
    const StmtList program = parser.parse();

    std::optional<Value> result;
    for (const auto& stmt : program) {
        if (stmt->kind == StmtKind::Expression) {
            result = evaluate(*static_cast<const ExpressionStmt&>(*stmt).expr);
        } else {
            execute(*stmt);
            result.reset();
        }
    }
    return result;
}

void Interpreter::executeBlock(const StmtList& statements, std::shared_ptr<Environment> scope) {
    ScopeGuard guard(env_, std::move(scope));
    for (const auto& stmt : statements) {
        execute(*stmt);
    }
}

Value Interpreter::callFunction(const Value& callee, const std::vector<Value>& args, int line) {
    if (!callee.isCallable()) {
        runtimeError(line, "Can only call functions, got " + callee.typeName());
    }
    const auto& function = callee.asCallable();
    if (function->arity() >= 0 && args.size() != static_cast<std::size_t>(function->arity())) {
        runtimeError(line, "Function '" + function->name() + "' expects " + std::to_string(function->arity()) +
                               " argument(s) but got " + std::to_string(args.size()));
    }
    if (callDepth_ >= kMaxCallDepth) {
        runtimeError(line, "Stack overflow (maximum call depth of " + std::to_string(kMaxCallDepth) + " exceeded)");
    }
    DepthGuard depth(callDepth_);
    return function->call(*this, args, line);
}

std::vector<std::pair<std::string, Value>> Interpreter::userGlobals() const {
    std::vector<std::pair<std::string, Value>> result;
    for (const auto& [name, value] : globals_->values()) {
        if (!isBuiltin(name)) {
            result.emplace_back(name, value);
        }
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return result;
}

// ---------------------------------------------------------------- Statements

void Interpreter::execute(const Stmt& stmt) {
    switch (stmt.kind) {
        case StmtKind::Expression:
            evaluate(*static_cast<const ExpressionStmt&>(stmt).expr);
            return;
        case StmtKind::Let: {
            const auto& s = static_cast<const LetStmt&>(stmt);
            env_->define(s.name, s.initializer ? evaluate(*s.initializer) : Value::nil());
            return;
        }
        case StmtKind::Block:
            executeBlock(static_cast<const BlockStmt&>(stmt).statements, std::make_shared<Environment>(env_));
            return;
        case StmtKind::If: {
            const auto& s = static_cast<const IfStmt&>(stmt);
            if (evaluate(*s.condition).isTruthy()) {
                execute(*s.thenBranch);
            } else if (s.elseBranch) {
                execute(*s.elseBranch);
            }
            return;
        }
        case StmtKind::While: {
            const auto& s = static_cast<const WhileStmt&>(stmt);
            while (evaluate(*s.condition).isTruthy()) {
                try {
                    execute(*s.body);
                } catch (const BreakSignal&) {
                    break;
                } catch (const ContinueSignal&) {
                }
            }
            return;
        }
        case StmtKind::For:
            executeFor(static_cast<const ForStmt&>(stmt));
            return;
        case StmtKind::Function: {
            const auto& function = *static_cast<const FunctionStmt&>(stmt).function;
            env_->define(function.name, makeFunction(function));
            return;
        }
        case StmtKind::Return: {
            const auto& s = static_cast<const ReturnStmt&>(stmt);
            throw ReturnSignal{s.value ? evaluate(*s.value) : Value::nil()};
        }
        case StmtKind::Break:
            throw BreakSignal{};
        case StmtKind::Continue:
            throw ContinueSignal{};
    }
}

void Interpreter::executeFor(const ForStmt& stmt) {
    // The loop variable lives in its own scope so it does not leak after the loop.
    ScopeGuard guard(env_, std::make_shared<Environment>(env_));
    if (stmt.initializer) {
        execute(*stmt.initializer);
    }
    for (;;) {
        if (stmt.condition && !evaluate(*stmt.condition).isTruthy()) {
            break;
        }
        try {
            execute(*stmt.body);
        } catch (const BreakSignal&) {
            break;
        } catch (const ContinueSignal&) {
        }
        if (stmt.increment) {
            evaluate(*stmt.increment);
        }
    }
}

// ---------------------------------------------------------------- Expressions

Value Interpreter::evaluate(const Expr& expr) {
    switch (expr.kind) {
        case ExprKind::Literal:
            return evaluateLiteral(static_cast<const LiteralExpr&>(expr));
        case ExprKind::Variable:
            return env_->get(static_cast<const VariableExpr&>(expr).name, expr.line);
        case ExprKind::Assign: {
            const auto& e = static_cast<const AssignExpr&>(expr);
            Value value = evaluate(*e.value);
            env_->assign(e.name, value, e.line);
            return value;
        }
        case ExprKind::Unary:
            return evaluateUnary(static_cast<const UnaryExpr&>(expr));
        case ExprKind::Binary:
            return evaluateBinary(static_cast<const BinaryExpr&>(expr));
        case ExprKind::Logical:
            return evaluateLogical(static_cast<const BinaryExpr&>(expr));
        case ExprKind::Call:
            return evaluateCall(static_cast<const CallExpr&>(expr));
        case ExprKind::List:
            return evaluateList(static_cast<const ListExpr&>(expr));
        case ExprKind::Index:
            return evaluateIndex(static_cast<const IndexExpr&>(expr));
        case ExprKind::IndexAssign:
            return evaluateIndexAssign(static_cast<const IndexAssignExpr&>(expr));
        case ExprKind::Function:
            return makeFunction(static_cast<const FunctionExpr&>(expr));
    }
    runtimeError(expr.line, "Unknown expression");
}

Value Interpreter::evaluateLiteral(const LiteralExpr& expr) const {
    switch (expr.literalKind) {
        case LiteralKind::Nil: return Value::nil();
        case LiteralKind::Boolean: return Value::fromBool(expr.boolValue);
        case LiteralKind::Number: return Value::fromNumber(expr.numberValue);
        case LiteralKind::String: return Value::fromString(expr.stringValue);
    }
    return Value::nil();
}

Value Interpreter::evaluateUnary(const UnaryExpr& expr) {
    const Value right = evaluate(*expr.right);
    if (expr.op == TokenType::Bang) {
        return Value::fromBool(!right.isTruthy());
    }
    if (!right.isNumber()) {
        runtimeError(expr.line, "Operand of unary '-' must be a number, got " + right.typeName());
    }
    return Value::fromNumber(-right.asNumber());
}

Value Interpreter::evaluateBinary(const BinaryExpr& expr) {
    const Value lhs = evaluate(*expr.left);
    const Value rhs = evaluate(*expr.right);
    const int line = expr.line;

    switch (expr.op) {
        case TokenType::Plus:
            if (lhs.isNumber() && rhs.isNumber()) {
                return Value::fromNumber(lhs.asNumber() + rhs.asNumber());
            }
            if (lhs.isString() || rhs.isString()) {
                return Value::fromString(lhs.toString() + rhs.toString());
            }
            if (lhs.isList() && rhs.isList()) {
                std::vector<Value> items = lhs.asList()->items;
                const auto& more = rhs.asList()->items;
                items.insert(items.end(), more.begin(), more.end());
                return Value::fromList(std::move(items));
            }
            runtimeError(line, "Operands of '+' must be two numbers, two lists, or include a string; got " +
                                   lhs.typeName() + " and " + rhs.typeName());
        case TokenType::Minus:
            requireNumbers(lhs, rhs, expr.op, line);
            return Value::fromNumber(lhs.asNumber() - rhs.asNumber());
        case TokenType::Star:
            requireNumbers(lhs, rhs, expr.op, line);
            return Value::fromNumber(lhs.asNumber() * rhs.asNumber());
        case TokenType::Slash:
            requireNumbers(lhs, rhs, expr.op, line);
            if (rhs.asNumber() == 0) {
                runtimeError(line, "Division by zero");
            }
            return Value::fromNumber(lhs.asNumber() / rhs.asNumber());
        case TokenType::Percent:
            requireNumbers(lhs, rhs, expr.op, line);
            if (rhs.asNumber() == 0) {
                runtimeError(line, "Modulo by zero");
            }
            return Value::fromNumber(std::fmod(lhs.asNumber(), rhs.asNumber()));
        case TokenType::EqualEqual:
            return Value::fromBool(lhs == rhs);
        case TokenType::BangEqual:
            return Value::fromBool(lhs != rhs);
        case TokenType::Less:
        case TokenType::LessEqual:
        case TokenType::Greater:
        case TokenType::GreaterEqual: {
            int order = 0;
            if (lhs.isNumber() && rhs.isNumber()) {
                order = lhs.asNumber() < rhs.asNumber() ? -1 : (lhs.asNumber() > rhs.asNumber() ? 1 : 0);
                if (std::isnan(lhs.asNumber()) || std::isnan(rhs.asNumber())) {
                    return Value::fromBool(false);
                }
            } else if (lhs.isString() && rhs.isString()) {
                order = lhs.asString().compare(rhs.asString());
            } else {
                runtimeError(line, "Operands of '" + operatorSymbol(expr.op) +
                                       "' must be two numbers or two strings, got " + lhs.typeName() + " and " +
                                       rhs.typeName());
            }
            switch (expr.op) {
                case TokenType::Less: return Value::fromBool(order < 0);
                case TokenType::LessEqual: return Value::fromBool(order <= 0);
                case TokenType::Greater: return Value::fromBool(order > 0);
                default: return Value::fromBool(order >= 0);
            }
        }
        default:
            runtimeError(line, "Unknown binary operator '" + operatorSymbol(expr.op) + "'");
    }
}

Value Interpreter::evaluateLogical(const BinaryExpr& expr) {
    Value lhs = evaluate(*expr.left);
    if (expr.op == TokenType::Or ? lhs.isTruthy() : !lhs.isTruthy()) {
        return lhs; // short-circuit
    }
    return evaluate(*expr.right);
}

Value Interpreter::evaluateCall(const CallExpr& expr) {
    const Value callee = evaluate(*expr.callee);
    std::vector<Value> args;
    args.reserve(expr.arguments.size());
    for (const auto& argument : expr.arguments) {
        args.push_back(evaluate(*argument));
    }
    return callFunction(callee, args, expr.line);
}

Value Interpreter::evaluateList(const ListExpr& expr) {
    std::vector<Value> items;
    items.reserve(expr.elements.size());
    for (const auto& element : expr.elements) {
        items.push_back(evaluate(*element));
    }
    return Value::fromList(std::move(items));
}

Value Interpreter::evaluateIndex(const IndexExpr& expr) {
    const Value object = evaluate(*expr.object);
    const Value index = evaluate(*expr.index);
    if (object.isList()) {
        const auto& items = object.asList()->items;
        return items[resolveIndex(index, items.size(), expr.line)];
    }
    if (object.isString()) {
        const std::string& text = object.asString();
        return Value::fromString(std::string(1, text[resolveIndex(index, text.size(), expr.line)]));
    }
    runtimeError(expr.line, "Cannot index into a value of type " + object.typeName());
}

Value Interpreter::evaluateIndexAssign(const IndexAssignExpr& expr) {
    const Value object = evaluate(*expr.object);
    const Value index = evaluate(*expr.index);
    Value value = evaluate(*expr.value);
    if (!object.isList()) {
        runtimeError(expr.line, "Only list elements can be assigned, got " + object.typeName());
    }
    auto& items = object.asList()->items;
    items[resolveIndex(index, items.size(), expr.line)] = value;
    return value;
}

Value Interpreter::makeFunction(const FunctionExpr& expr) {
    return Value::fromCallable(std::make_shared<UserFunction>(expr.name, expr.params, expr.body, env_));
}

} // namespace minilang
