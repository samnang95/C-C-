#include "ui/ConsoleUI.hpp"

namespace minilang {

void printBanner(std::ostream& out) {
    out << "Mini Interpreter (C++17) — type :help for the language guide, :quit to exit.\n";
}

void printHelp(std::ostream& out) {
    out << "Language\n"
           "  let x = 10;                      declare a variable (';' optional at line end)\n"
           "  x = x + 1;                       assign\n"
           "  if (x > 5) { ... } else { ... }  conditionals\n"
           "  while (cond) { ... }             loops, with break / continue\n"
           "  for (let i = 0; i < 3; i = i + 1) { ... }\n"
           "  fn add(a, b) { return a + b; }   named function\n"
           "  let sq = fn(n) { return n * n; } anonymous function / closure\n"
           "  let xs = [1, 2, 3]; xs[0] = 9;   lists (negative indexes count from the end)\n"
           "  + - * / %  == != < <= > >=  and/&& or/|| !   operators\n"
           "  // line comment   /* block comment */\n"
           "\n"
           "Built-ins\n"
           "  print(...)  len(x)  str(x)  num(x)  type(x)  push(list, v)  pop(list)\n"
           "  range(n) / range(a, b)  clock()  sqrt(n)  floor(n)  abs(n)  input([prompt])\n"
           "\n"
           "REPL commands\n"
           "  :help           show this help\n"
           "  :env            list user-defined global variables and functions\n"
           "  :history        show input history (saved to data/repl_history.db)\n"
           "  :load <file>    run a script file in this session\n"
           "  :clear          clear the screen\n"
           "  :quit / exit    save history and exit\n";
}

void printHistory(std::ostream& out, const std::vector<std::string>& entries) {
    if (entries.empty()) {
        out << "(history is empty)\n";
        return;
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        out << "  " << (i + 1) << "  ";
        for (const char c : entries[i]) {
            out << c;
            if (c == '\n') out << "     ";
        }
        out << '\n';
    }
}

void printGlobals(std::ostream& out, const std::vector<std::pair<std::string, Value>>& globals) {
    if (globals.empty()) {
        out << "(no user-defined globals)\n";
        return;
    }
    for (const auto& [name, value] : globals) {
        out << "  " << name << " = " << value.repr() << '\n';
    }
}

std::string buildPrompt(bool continuation) { return continuation ? "...   " : "mini> "; }

bool needsMoreInput(const std::string& source) {
    int depth = 0;
    bool inString = false;
    bool inBlockComment = false;
    char quote = '\0';

    for (std::size_t i = 0; i < source.size(); ++i) {
        const char c = source[i];
        const char next = i + 1 < source.size() ? source[i + 1] : '\0';

        if (inBlockComment) {
            if (c == '*' && next == '/') {
                inBlockComment = false;
                ++i;
            }
            continue;
        }
        if (inString) {
            if (c == '\\') {
                ++i; // skip escaped character
            } else if (c == quote) {
                inString = false;
            }
            continue;
        }
        if (c == '/' && next == '/') {
            while (i < source.size() && source[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && next == '*') {
            inBlockComment = true;
            ++i;
            continue;
        }
        if (c == '"' || c == '\'') {
            inString = true;
            quote = c;
        } else if (c == '(' || c == '[' || c == '{') {
            ++depth;
        } else if (c == ')' || c == ']' || c == '}') {
            --depth;
        }
    }
    return inString || inBlockComment || depth > 0;
}

} // namespace minilang
