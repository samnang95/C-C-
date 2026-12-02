#pragma once

#include <stdexcept>
#include <string>

namespace minilang {

enum class ErrorKind { Syntax, Runtime };

// Every error the language reports (lexing, parsing, or evaluation) is a ScriptError.
class ScriptError : public std::runtime_error {
public:
    ScriptError(ErrorKind kind, int line, const std::string& message)
        : std::runtime_error(format(kind, line, message)), kind_(kind), line_(line), message_(message) {}

    ErrorKind kind() const noexcept { return kind_; }
    int line() const noexcept { return line_; }
    const std::string& message() const noexcept { return message_; }

private:
    static std::string format(ErrorKind kind, int line, const std::string& message) {
        const char* label = kind == ErrorKind::Syntax ? "SyntaxError" : "RuntimeError";
        return "[line " + std::to_string(line) + "] " + label + ": " + message;
    }

    ErrorKind kind_;
    int line_;
    std::string message_;
};

} // namespace minilang
