# Mini Interpreter (C++)

A modular, dependency-free C++17 tree-walking interpreter for a small dynamically typed scripting language. It features a hand-written lexer, a recursive-descent parser that builds an AST, lexical scoping with closures, first-class and anonymous functions, lists, `break`/`continue`, a standard library of built-ins, line-numbered syntax and runtime errors, and an interactive REPL with multi-line input and persistent history in `data/repl_history.db`.

## Project Structure

```text
11-mini-interpreter/
├── build/
├── data/
│   └── examples/
│       ├── closures.mini
│       ├── fibonacci.mini
│       └── lists.mini
├── src/
│   ├── main.cpp
│   ├── core/
│   │   └── ScriptError.hpp
│   ├── lexer/
│   │   ├── Token.hpp
│   │   ├── Lexer.hpp
│   │   └── Lexer.cpp
│   ├── parser/
│   │   ├── Ast.hpp
│   │   ├── Ast.cpp
│   │   ├── Parser.hpp
│   │   └── Parser.cpp
│   ├── runtime/
│   │   ├── Value.hpp / Value.cpp
│   │   ├── Environment.hpp / Environment.cpp
│   │   ├── Callables.hpp / Callables.cpp
│   │   ├── Builtins.hpp / Builtins.cpp
│   │   ├── Signals.hpp
│   │   ├── Interpreter.hpp
│   │   └── Interpreter.cpp
│   └── ui/
│       ├── ConsoleUI.hpp / ConsoleUI.cpp
│       ├── Repl.hpp / Repl.cpp
│       └── ReplHistory.hpp / ReplHistory.cpp
├── tests/
│   ├── test_frontend.cpp
│   └── test_runtime.cpp
├── .gitignore
├── compile_flags.txt
├── Makefile
└── README.md
```

## Build, Run & Test

```sh
# Build executable into build/mini_interpreter
make

# Start the interactive REPL
make run

# Run a script file
./build/mini_interpreter data/examples/fibonacci.mini

# Run unit tests
make test

# Clean build artifacts
make clean
```

Script mode exits with `65` on a syntax error, `70` on a runtime error, and `66` if the file cannot be opened.

## Language Tour

```js
// Variables and arithmetic (';' is optional at the end of a line before '}' or EOF)
let name = "world";
let n = 7 / 2;                       // 3.5 — all numbers are doubles
print("hello " + name, n, 2.5e3);    // hello world 3.5 2500

// Control flow
if (n > 3 and name != "") { print("big"); } else { print("small"); }
for (let i = 0; i < 5; i = i + 1) {
    if (i == 1) continue;
    if (i == 4) break;
    print(i);
}

// Functions, recursion, closures
fn fact(k) { if (k <= 1) return 1; return k * fact(k - 1); }
fn makeCounter() {
    let count = 0;
    return fn() { count = count + 1; return count; };
}
let next = makeCounter();
next(); print(next());               // 2

// Lists (reference semantics, negative indexes count from the end)
let xs = [3, 1, 2];
xs[0] = 10;
push(xs, 4);
print(xs, xs[-1], len(xs));          // [10, 1, 2, 4] 4 4
```

### Types & Semantics

| Type | Examples | Notes |
| --- | --- | --- |
| `nil` | `nil` | Absence of a value. |
| `bool` | `true`, `false` | Only `nil` and `false` are falsy; `0` and `""` are truthy. |
| `number` | `42`, `3.14`, `1e-3` | 64-bit floating point. |
| `string` | `"hi\n"`, `'single'` | Escapes: `\n \t \r \\ \" \'`. Indexable: `s[0]`. |
| `list` | `[1, "a", [2]]` | Mutable, shared by reference; `==` compares structurally. |
| `function` | `fn(x) { ... }` | First-class; captures its defining scope. |

### Operators (lowest to highest precedence)

| Operator | Description |
| --- | --- |
| `=` | Assignment to a variable or list element (right-associative). |
| `or` / `\|\|` | Logical OR (short-circuit, returns the deciding operand). |
| `and` / `&&` | Logical AND (short-circuit). |
| `==` `!=` | Equality. |
| `<` `<=` `>` `>=` | Comparison of two numbers or two strings. |
| `+` `-` | Add, subtract; `+` also concatenates strings (with auto-conversion) and lists. |
| `*` `/` `%` | Multiply, divide, modulo (division/modulo by zero is a runtime error). |
| `!` `-` | Logical NOT, numeric negation. |
| `f(...)` `x[i]` | Call, index. |

## Built-in Functions

| Function | Description |
| --- | --- |
| `print(...)` | Print arguments separated by spaces, followed by a newline. |
| `len(x)` | Length of a string or list. |
| `str(x)` | Convert any value to its string form. |
| `num(x)` | Convert a string or bool to a number. |
| `type(x)` | Type name: `nil`, `bool`, `number`, `string`, `list`, `function`. |
| `push(list, v)` / `pop(list)` | Append to / remove from the end of a list. |
| `range(n)` / `range(a, b)` | List of integers `[0, n)` or `[a, b)`. |
| `clock()` | Monotonic time in seconds (for benchmarking). |
| `sqrt(n)` / `floor(n)` / `abs(n)` | Math helpers. |
| `input([prompt])` | Read a line from standard input (`nil` at end of input). |

## REPL Commands

| Command | Description |
| --- | --- |
| `:help` | Show the language guide and commands. |
| `:env` | List user-defined global variables and functions. |
| `:history` | Show input history (persisted to `data/repl_history.db`). |
| `:load <file>` | Run a script file inside the current session. |
| `:clear` | Clear the terminal screen. |
| `:quit` / `exit` | Save history and exit. |

Unclosed `(`, `[`, `{`, strings, or block comments continue onto the next line with a `...` prompt. The value of a bare expression is echoed (e.g. `1 + 2` prints `3`).

## Architecture

1. **Lexer** (`src/lexer`) — scans source text into `Token`s, handling comments, string escapes, numbers with exponents, and keywords.
2. **Parser** (`src/parser`) — recursive descent over the token stream, producing a shared-pointer AST. It enforces placement rules (`break`/`continue` only in loops, `return` only in functions) at parse time.
3. **Runtime** (`src/runtime`) — `Interpreter` walks the AST. `Environment` chains implement lexical scoping; `UserFunction` captures its closure environment; `return`/`break`/`continue` unwind via dedicated signal types. Recursion is capped at 1000 calls with a clean `Stack overflow` error.
4. **UI** (`src/ui`) — `Repl` drives the read-eval-print loop over any streams (fully unit-tested with `std::stringstream`), and `ReplHistory` persists input.
