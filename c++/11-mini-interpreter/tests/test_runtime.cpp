#include "core/ScriptError.hpp"
#include "runtime/Interpreter.hpp"
#include "ui/ConsoleUI.hpp"
#include "ui/Repl.hpp"
#include "ui/ReplHistory.hpp"

#include <cassert>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

using namespace minilang;

namespace {

std::string run(const std::string& source) {
    std::ostringstream out;
    Interpreter interpreter(out);
    interpreter.run(source);
    return out.str();
}

bool runtimeErrorContains(const std::string& source, const std::string& needle) {
    try {
        run(source);
    } catch (const ScriptError& error) {
        return error.kind() == ErrorKind::Runtime && std::string(error.what()).find(needle) != std::string::npos;
    }
    return false;
}

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

} // namespace

int main() {
    // 1. Arithmetic, strings, number formatting
    assert(run("print(1 + 2 * 3, \"x\" + 1, 7 / 2, 7 % 3, -2);") == "7 x1 3.5 1 -2\n");
    assert(run("print(0.1 + 0.2, 1e3 == 1000, 10 / 4);") == "0.3 true 2.5\n");
    assert(run("let s = \"ab\"; print(s + s, len(s), s[1], s[-1]);") == "abab 2 b b\n");

    // 2. Truthiness, equality, short-circuit logic
    assert(run("print(nil or \"default\", 0 and \"zero is truthy\", !nil, 1 == 1.0, [1, 2] == [1, 2], \"a\" < \"b\");") ==
           "default zero is truthy true true true true\n");
    assert(run("let called = false; fn f() { called = true; return true; } false and f(); print(called);") ==
           "false\n");

    // 3. Scoping, closures, recursion
    assert(run("let x = \"outer\"; { let x = \"inner\"; print(x); } print(x);") == "inner\nouter\n");
    assert(run("fn mk() { let c = 0; return fn() { c = c + 1; return c; }; }"
               "let a = mk(); let b = mk(); a(); a(); print(a(), b());") == "3 1\n");
    assert(run("fn fib(n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2); } print(fib(15));") == "610\n");
    assert(run("fn add(a, b) { return a + b; } print(add, fn() {}, print, type(add));") ==
           "<fn add> <fn> <builtin print> function\n");

    // 4. Loops with break / continue
    assert(run("let out = []; for (let i = 0; i < 10; i = i + 1) { if (i % 2 == 0) continue; if (i > 7) break; push(out, i); } print(out);") ==
           "[1, 3, 5, 7]\n");
    assert(run("let n = 0; while (true) { n = n + 1; if (n == 5) break; } print(n);") == "5\n");
    assert(runtimeErrorContains("for (let i = 0; i < 1; i = i + 1) {} print(i);", "Undefined variable 'i'"));

    // 5. Lists
    assert(run("let xs = [1, \"two\", [3]]; xs[0] = 10; push(xs, nil); print(xs); print(len(xs), pop(xs), len(xs));") ==
           "[10, \"two\", [3], nil]\n4 nil 3\n");
    assert(run("print([1] + [2, 3], range(3), range(2, 5), [[1, 2], [3]][1][0]);") ==
           "[1, 2, 3] [0, 1, 2] [2, 3, 4] 3\n");
    assert(run("let a = [1]; let b = a; push(b, 2); print(a);") == "[1, 2]\n"); // reference semantics

    // 6. Built-ins
    assert(run("print(type(1), type(\"s\"), type(nil), type(true), type([]), str(42) + \"!\", num(\" 12.5 \") * 2, "
               "sqrt(16), floor(2.7), abs(-3), num(true));") ==
           "number string nil bool list 42! 25 4 2 3 1\n");
    {
        std::istringstream in("Ada\n");
        std::ostringstream out;
        Interpreter interpreter(out, in);
        interpreter.run("let n = input(\"name? \"); print(\"hi \" + n); print(input());");
        assert(out.str() == "name? hi Ada\nnil\n");
    }

    // 7. run() returns the trailing expression value and keeps state between calls
    {
        std::ostringstream out;
        Interpreter interpreter(out);
        const auto value = interpreter.run("let a = 20; a + 22");
        assert(value && value->isNumber() && value->asNumber() == 42);
        assert(!interpreter.run("let b = 1;"));
        assert(interpreter.run("a + b")->asNumber() == 21);

        const auto globals = interpreter.userGlobals();
        assert(globals.size() == 2 && globals[0].first == "a" && globals[1].first == "b");
        assert(interpreter.isBuiltin("print") && !interpreter.isBuiltin("a"));
    }

    // 8. Runtime errors
    assert(runtimeErrorContains("print(y);", "Undefined variable 'y'"));
    assert(runtimeErrorContains("undefinedVar = 3;", "Undefined variable 'undefinedVar'"));
    assert(runtimeErrorContains("1 / 0;", "Division by zero"));
    assert(runtimeErrorContains("5 % 0;", "Modulo by zero"));
    assert(runtimeErrorContains("\"a\" - 1;", "Operands of '-' must be numbers, got string and number"));
    assert(runtimeErrorContains("-\"a\";", "Operand of unary '-' must be a number"));
    assert(runtimeErrorContains("1 < \"2\";", "must be two numbers or two strings"));
    assert(runtimeErrorContains("let f = fn(a) { return a; }; f(1, 2);", "expects 1 argument(s) but got 2"));
    assert(runtimeErrorContains("range(1, 2, 3);", "expects 1-2 argument(s) but got 3"));
    assert(runtimeErrorContains("[1, 2][5];", "Index 5 out of range for length 2"));
    assert(runtimeErrorContains("[1, 2][0.5];", "Index must be an integer"));
    assert(runtimeErrorContains("let s = \"abc\"; s[0] = \"z\";", "Only list elements can be assigned"));
    assert(runtimeErrorContains("\"x\"();", "Can only call functions, got string"));
    assert(runtimeErrorContains("fn loop(n) { return loop(n + 1); } loop(0);", "Stack overflow"));
    assert(runtimeErrorContains("num(\"abc\");", "Cannot convert \"abc\" to number"));
    assert(runtimeErrorContains("pop([]);", "Cannot pop from an empty list"));
    assert(runtimeErrorContains("len(5);", "expects a string or list, got number"));

    try {
        run("let a = 1;\nlet b = 2;\nprint(a + nil);");
        assert(false && "expected a runtime error");
    } catch (const ScriptError& error) {
        assert(error.line() == 3);
        assert(error.kind() == ErrorKind::Runtime);
    }

    // 9. Scope is restored after an error inside a function; session stays usable
    {
        std::ostringstream out;
        Interpreter interpreter(out);
        interpreter.run("let g = 1; fn bad() { let local = 2; return nil - 1; }");
        bool threw = false;
        try {
            interpreter.run("bad();");
        } catch (const ScriptError&) {
            threw = true;
        }
        assert(threw);
        interpreter.run("print(g);");
        assert(out.str() == "1\n");
        threw = false;
        try {
            interpreter.run("local;");
        } catch (const ScriptError&) {
            threw = true;
        }
        assert(threw);
        // Recursion depth counter was reset too.
        interpreter.run("fn deep(n) { if (n == 0) return 0; return deep(n - 1); } print(deep(900));");
    }

    // 10. needsMoreInput
    assert(needsMoreInput("fn f() {\n"));
    assert(needsMoreInput("let s = [1,\n"));
    assert(needsMoreInput("/* open\n"));
    assert(needsMoreInput("let s = \"still open\n"));
    assert(!needsMoreInput("print(\"{\")\n"));
    assert(!needsMoreInput("// {\n"));
    assert(!needsMoreInput("fn f() { return 1; }\n"));

    // 11. History encode/decode and persistence
    assert(ReplHistory::decode(ReplHistory::encode("a\\n\nb")) == "a\\n\nb");
    const std::string historyPath = "/tmp/test_minilang_history.db";
    std::remove(historyPath.c_str());

    // 12. REPL session: multi-line input, echo, commands, errors, exit
    {
        std::istringstream in(
            "let x = 2\n"
            "fn sq(n) {\n"
            "  return n * n;\n"
            "}\n"
            "sq(x) + 1\n"
            ":env\n"
            "print(\"hi\")\n"
            "nope + 1\n"
            ":history\n"
            ":bogus\n"
            ":load /nonexistent/file.mini\n"
            "exit\n"
            "print(\"never\")\n");
        std::ostringstream out;
        std::ostringstream err;
        Interpreter interpreter(out);
        ReplHistory history(historyPath);
        Repl repl(interpreter, history, in, out, err);
        repl.run();

        const std::string o = out.str();
        assert(contains(o, "mini> "));
        assert(contains(o, "...   "));
        assert(contains(o, "5\n"));
        assert(contains(o, "  sq = <fn sq>\n"));
        assert(contains(o, "  x = 2\n"));
        assert(contains(o, "hi\n"));
        assert(!contains(o, "never"));

        const std::string e = err.str();
        assert(contains(e, "Undefined variable 'nope'"));
        assert(contains(e, "Unknown command ':bogus'"));
        assert(contains(e, "Cannot open file '/nonexistent/file.mini'"));

        assert(history.entries().size() == 5);
        assert(history.entries()[1] == "fn sq(n) {\n  return n * n;\n}");
        assert(history.save());

        ReplHistory loaded(historyPath);
        assert(loaded.load());
        assert(loaded.entries() == history.entries());
    }
    std::remove(historyPath.c_str());

    // 13. Example scripts run cleanly and produce the expected results
    {
        std::string source;
        assert(readSourceFile("data/examples/fibonacci.mini", source));
        const std::string fib = run(source);
        assert(contains(fib, "fib(20) = 6765\n"));
        assert(contains(fib, "fibIter(50) = 12586269025\n"));

        assert(readSourceFile("data/examples/closures.mini", source));
        const std::string closures = run(source);
        assert(contains(closures, "counter() = 3\n"));
        assert(contains(closures, "compose(inc, double)(5) = 11\n"));

        assert(readSourceFile("data/examples/lists.mini", source));
        const std::string lists = run(source);
        assert(contains(lists, "sum: 55\n"));
        assert(contains(lists, "sorted: [1, 3, 5, 7, 9]\n"));
        assert(contains(lists, "\"FizzBuzz\"]"));
    }

    std::cout << "All runtime tests passed.\n";
    return 0;
}
