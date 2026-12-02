#include "core/ScriptError.hpp"
#include "runtime/Interpreter.hpp"
#include "ui/ConsoleUI.hpp"
#include "ui/Repl.hpp"
#include "ui/ReplHistory.hpp"

#include <iostream>
#include <string>

namespace {

// Exit codes follow sysexits.h: 64 usage, 65 bad input (syntax), 66 no input, 70 runtime failure.
int runFile(const std::string& path) {
    std::string source;
    if (!minilang::readSourceFile(path, source)) {
        std::cerr << "Cannot open file '" << path << "'\n";
        return 66;
    }
    minilang::Interpreter interpreter;
    try {
        interpreter.run(source);
    } catch (const minilang::ScriptError& error) {
        std::cerr << path << ": " << error.what() << '\n';
        return error.kind() == minilang::ErrorKind::Syntax ? 65 : 70;
    }
    return 0;
}

int runRepl() {
    minilang::Interpreter interpreter;
    minilang::ReplHistory history;
    history.load();

    minilang::printBanner(std::cout);
    minilang::Repl repl(interpreter, history, std::cin, std::cout, std::cerr);
    repl.run();

    history.save();
    std::cout << "Goodbye.\n";
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc > 2) {
        std::cerr << "Usage: " << argv[0] << " [script.mini]\n";
        return 64;
    }
    return argc == 2 ? runFile(argv[1]) : runRepl();
}
