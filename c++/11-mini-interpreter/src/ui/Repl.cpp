#include "ui/Repl.hpp"

#include "core/ScriptError.hpp"
#include "ui/ConsoleUI.hpp"

#include <fstream>
#include <sstream>

namespace minilang {

namespace {

std::string trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

} // namespace

bool readSourceFile(const std::string& path, std::string& contents) {
    std::ifstream in(path);
    if (!in) {
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    contents = buffer.str();
    return true;
}

Repl::Repl(Interpreter& interpreter, ReplHistory& history, std::istream& in, std::ostream& out, std::ostream& err)
    : interpreter_(interpreter), history_(history), in_(in), out_(out), err_(err) {}

void Repl::run() {
    std::string line;
    while (true) {
        out_ << buildPrompt(hasPendingInput()) << std::flush;
        if (!std::getline(in_, line)) {
            out_ << '\n';
            return;
        }
        if (!submit(line)) {
            return;
        }
    }
}

bool Repl::submit(const std::string& line) {
    if (buffer_.empty()) {
        const std::string command = trimmed(line);
        if (command.empty()) {
            return true;
        }
        if (command == "exit" || command == "quit") {
            return false;
        }
        if (command.front() == ':') {
            return handleCommand(command);
        }
    }

    buffer_ += line;
    buffer_ += '\n';
    if (needsMoreInput(buffer_)) {
        return true;
    }

    std::string source;
    source.swap(buffer_);
    history_.add(trimmed(source));
    evaluate(source, true);
    return true;
}

bool Repl::handleCommand(const std::string& command) {
    std::istringstream stream(command);
    std::string name;
    stream >> name;
    std::string argument;
    std::getline(stream, argument);
    argument = trimmed(argument);

    if (name == ":quit" || name == ":q" || name == ":exit") {
        return false;
    }
    if (name == ":help") {
        printHelp(out_);
    } else if (name == ":env") {
        printGlobals(out_, interpreter_.userGlobals());
    } else if (name == ":history") {
        printHistory(out_, history_.entries());
    } else if (name == ":clear") {
        out_ << "\033[2J\033[H";
    } else if (name == ":load") {
        std::string source;
        if (argument.empty()) {
            err_ << "Usage: :load <file>\n";
        } else if (!readSourceFile(argument, source)) {
            err_ << "Cannot open file '" << argument << "'\n";
        } else {
            evaluate(source, false);
        }
    } else {
        err_ << "Unknown command '" << name << "'. Type :help for a list of commands.\n";
    }
    return true;
}

void Repl::evaluate(const std::string& source, bool echoResult) {
    try {
        const auto result = interpreter_.run(source);
        if (echoResult && result && !result->isNil()) {
            out_ << result->repr() << '\n';
        }
    } catch (const ScriptError& error) {
        err_ << error.what() << '\n';
    }
}

} // namespace minilang
