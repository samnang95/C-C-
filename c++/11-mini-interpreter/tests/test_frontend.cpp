#include "core/ScriptError.hpp"
#include "lexer/Lexer.hpp"
#include "parser/Ast.hpp"
#include "parser/Parser.hpp"

#include <cassert>
#include <iostream>
#include <string>

using namespace minilang;

namespace {

StmtList parseSource(const std::string& source) {
    Lexer lexer(source);
    Parser parser(lexer.scanTokens());
    return parser.parse();
}

std::string exprOf(const std::string& source) {
    const StmtList program = parseSource(source);
    assert(program.size() == 1);
    assert(program[0]->kind == StmtKind::Expression);
    return toSExpr(*static_cast<const ExpressionStmt&>(*program[0]).expr);
}

bool syntaxErrorContains(const std::string& source, const std::string& needle) {
    try {
        parseSource(source);
    } catch (const ScriptError& error) {
        return error.kind() == ErrorKind::Syntax && std::string(error.what()).find(needle) != std::string::npos;
    }
    return false;
}

} // namespace

int main() {
    // 1. Lexer: tokens, literals, comments, line tracking
    {
        Lexer lexer("let x = 3.5; // comment\nx >= 2 && \"a\\n\" != nil");
        const auto tokens = lexer.scanTokens();
        assert(tokens.size() == 13);
        assert(tokens[0].type == TokenType::Let);
        assert(tokens[1].type == TokenType::Identifier && tokens[1].lexeme == "x");
        assert(tokens[3].type == TokenType::Number && tokens[3].numberValue == 3.5);
        assert(tokens[5].line == 2);
        assert(tokens[6].type == TokenType::GreaterEqual);
        assert(tokens[8].type == TokenType::And);
        assert(tokens[9].type == TokenType::String && tokens[9].stringValue == "a\n");
        assert(tokens[10].type == TokenType::BangEqual);
        assert(tokens[11].type == TokenType::Nil);
        assert(tokens[12].type == TokenType::EndOfFile);

        Lexer blockComment("/* multi\nline */ 'single' || 42");
        const auto more = blockComment.scanTokens();
        assert(more.size() == 4);
        assert(more[0].type == TokenType::String && more[0].stringValue == "single" && more[0].line == 2);
        assert(more[1].type == TokenType::Or);
    }

    // 2. Lexer errors
    assert(syntaxErrorContains("let s = \"open", "Unterminated string"));
    assert(syntaxErrorContains("let a = 1 @ 2;", "Unexpected character '@'"));
    assert(syntaxErrorContains("/* never closed", "Unterminated block comment"));
    assert(syntaxErrorContains("\"bad \\q\"", "Invalid escape sequence"));

    // 3. Parser: precedence and associativity
    assert(exprOf("1 + 2 * 3;") == "(+ 1 (* 2 3))");
    assert(exprOf("(1 + 2) * -3;") == "(* (+ 1 2) (- 3))");
    assert(exprOf("10 - 4 - 3;") == "(- (- 10 4) 3)");
    assert(exprOf("!(1 < 2) or x and y;") == "(or (! (< 1 2)) (and x y))");
    assert(exprOf("a == b != c;") == "(!= (== a b) c)");
    assert(exprOf("a = b = 3;") == "(= a (= b 3))");
    assert(exprOf("xs[0] = f(1, 2)[1];") == "(index= xs 0 (index (call f 1 2) 1))");
    assert(exprOf("[1, \"two\", nil, true,]") == "(list 1 \"two\" nil true)");
    assert(exprOf("fn(a, b) { return a; }") == "(fn <lambda> (a b))");
    assert(exprOf("make()(3)") == "(call (call make) 3)");

    // 4. Parser: statements
    {
        const StmtList program = parseSource(
            "fn add(a, b) { return a + b; }\n"
            "let r = add(1, 2);\n"
            "if (r > 2) { r = 0; } else r = 1;\n"
            "while (r < 3) r = r + 1;\n"
            "for (let i = 0; i < 3; i = i + 1) { continue; }\n"
            "{ let scoped = 1 }");
        assert(program.size() == 6);
        assert(program[0]->kind == StmtKind::Function);
        assert(program[1]->kind == StmtKind::Let);
        assert(program[2]->kind == StmtKind::If);
        assert(program[3]->kind == StmtKind::While);
        assert(program[4]->kind == StmtKind::For);
        assert(program[5]->kind == StmtKind::Block);

        const auto& fnStmt = static_cast<const FunctionStmt&>(*program[0]);
        assert(fnStmt.function->name == "add");
        assert(fnStmt.function->params.size() == 2);
        assert(fnStmt.function->body->size() == 1);

        const auto& ifStmt = static_cast<const IfStmt&>(*program[2]);
        assert(ifStmt.line == 3 && ifStmt.elseBranch != nullptr);

        const auto& forStmt = static_cast<const ForStmt&>(*program[4]);
        assert(forStmt.initializer && forStmt.condition && forStmt.increment);
    }

    // 5. Optional semicolons before '}', at end of input, and after '}'
    assert(parseSource("let f = fn(x) { return x }\nf(1)").size() == 2);

    // 6. Syntax errors
    assert(syntaxErrorContains("let = 5;", "Expected variable name"));
    assert(syntaxErrorContains("1 + ;", "Expected expression at ';'"));
    assert(syntaxErrorContains("print(1", "Expected ')' after arguments at end of input"));
    assert(syntaxErrorContains("break;", "'break' outside of a loop"));
    assert(syntaxErrorContains("continue;", "'continue' outside of a loop"));
    assert(syntaxErrorContains("return 1;", "'return' outside of a function"));
    assert(syntaxErrorContains("1 = 2;", "Invalid assignment target"));
    assert(syntaxErrorContains("while (true) { fn f() { break; } }", "'break' outside of a loop"));
    assert(syntaxErrorContains("let a = 1 let b = 2;", "Expected ';'"));
    assert(syntaxErrorContains("fn f(a, a) {}", "Duplicate parameter 'a'"));
    assert(syntaxErrorContains("if x > 1 {}", "Expected '(' after 'if'"));

    std::cout << "All frontend tests passed.\n";
    return 0;
}
