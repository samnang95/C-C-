#include "parser/Ast.hpp"

#include <sstream>

namespace minilang {

std::string operatorSymbol(TokenType type) {
    switch (type) {
        case TokenType::Plus: return "+";
        case TokenType::Minus: return "-";
        case TokenType::Star: return "*";
        case TokenType::Slash: return "/";
        case TokenType::Percent: return "%";
        case TokenType::Bang: return "!";
        case TokenType::BangEqual: return "!=";
        case TokenType::Equal: return "=";
        case TokenType::EqualEqual: return "==";
        case TokenType::Greater: return ">";
        case TokenType::GreaterEqual: return ">=";
        case TokenType::Less: return "<";
        case TokenType::LessEqual: return "<=";
        case TokenType::And: return "and";
        case TokenType::Or: return "or";
        default: return "?";
    }
}

namespace {

std::string quote(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            default: out += c;
        }
    }
    return out + "\"";
}

std::string join(const std::string& head, const std::vector<ExprPtr>& items) {
    std::string out = "(" + head;
    for (const auto& item : items) {
        out += " " + toSExpr(*item);
    }
    return out + ")";
}

} // namespace

std::string toSExpr(const Expr& expr) {
    switch (expr.kind) {
        case ExprKind::Literal: {
            const auto& e = static_cast<const LiteralExpr&>(expr);
            switch (e.literalKind) {
                case LiteralKind::Nil: return "nil";
                case LiteralKind::Boolean: return e.boolValue ? "true" : "false";
                case LiteralKind::String: return quote(e.stringValue);
                case LiteralKind::Number: {
                    std::ostringstream os;
                    os.precision(15);
                    os << e.numberValue;
                    return os.str();
                }
            }
            return "?";
        }
        case ExprKind::Variable:
            return static_cast<const VariableExpr&>(expr).name;
        case ExprKind::Assign: {
            const auto& e = static_cast<const AssignExpr&>(expr);
            return "(= " + e.name + " " + toSExpr(*e.value) + ")";
        }
        case ExprKind::Unary: {
            const auto& e = static_cast<const UnaryExpr&>(expr);
            return "(" + operatorSymbol(e.op) + " " + toSExpr(*e.right) + ")";
        }
        case ExprKind::Binary:
        case ExprKind::Logical: {
            const auto& e = static_cast<const BinaryExpr&>(expr);
            return "(" + operatorSymbol(e.op) + " " + toSExpr(*e.left) + " " + toSExpr(*e.right) + ")";
        }
        case ExprKind::Call: {
            const auto& e = static_cast<const CallExpr&>(expr);
            return join("call " + toSExpr(*e.callee), e.arguments);
        }
        case ExprKind::List:
            return join("list", static_cast<const ListExpr&>(expr).elements);
        case ExprKind::Index: {
            const auto& e = static_cast<const IndexExpr&>(expr);
            return "(index " + toSExpr(*e.object) + " " + toSExpr(*e.index) + ")";
        }
        case ExprKind::IndexAssign: {
            const auto& e = static_cast<const IndexAssignExpr&>(expr);
            return "(index= " + toSExpr(*e.object) + " " + toSExpr(*e.index) + " " + toSExpr(*e.value) + ")";
        }
        case ExprKind::Function: {
            const auto& e = static_cast<const FunctionExpr&>(expr);
            std::string out = "(fn " + (e.name.empty() ? std::string("<lambda>") : e.name) + " (";
            for (std::size_t i = 0; i < e.params.size(); ++i) {
                out += (i ? " " : "") + e.params[i];
            }
            return out + "))";
        }
    }
    return "?";
}

} // namespace minilang
