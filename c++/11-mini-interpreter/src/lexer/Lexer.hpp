#pragma once

#include "lexer/Token.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace minilang {

// Converts source text into a flat token stream terminated by EndOfFile.
// Throws ScriptError(ErrorKind::Syntax) on malformed input.
class Lexer {
public:
    explicit Lexer(std::string source);

    std::vector<Token> scanTokens();

private:
    void scanToken();
    void scanString(char quote);
    void scanNumber();
    void scanIdentifier();
    void skipBlockComment();

    char advance();
    bool match(char expected);
    char peek() const;
    char peekNext() const;
    bool isAtEnd() const;
    void addToken(TokenType type);

    std::string source_;
    std::vector<Token> tokens_;
    std::size_t start_ = 0;
    std::size_t current_ = 0;
    int line_ = 1;
};

} // namespace minilang
