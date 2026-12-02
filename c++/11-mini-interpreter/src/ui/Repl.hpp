#pragma once

#include "runtime/Interpreter.hpp"
#include "ui/ReplHistory.hpp"

#include <istream>
#include <ostream>
#include <string>

namespace minilang {

// Reads a whole file into `contents`. Returns false if it cannot be opened.
bool readSourceFile(const std::string& path, std::string& contents);

// Interactive read-eval-print loop with multi-line input and `:` meta-commands.
class Repl {
public:
    Repl(Interpreter& interpreter, ReplHistory& history, std::istream& in, std::ostream& out, std::ostream& err);

    // Runs until end of input or an exit command.
    void run();
    // Feeds one physical line; returns false when the session should end.
    bool submit(const std::string& line);
    bool hasPendingInput() const { return !buffer_.empty(); }

private:
    bool handleCommand(const std::string& command);
    void evaluate(const std::string& source, bool echoResult);

    Interpreter& interpreter_;
    ReplHistory& history_;
    std::istream& in_;
    std::ostream& out_;
    std::ostream& err_;
    std::string buffer_;
};

} // namespace minilang
