#pragma once

#include <string>

namespace minilang {

enum class TokenType {
    // Punctuation
    LeftParen, RightParen, LeftBrace, RightBrace, LeftBracket, RightBracket, Comma, Semicolon,
    // Arithmetic
    Plus, Minus, Star, Slash, Percent,
    // Comparison & logic
    Bang, BangEqual, Equal, EqualEqual, Greater, GreaterEqual, Less, LessEqual,
    // Literals
    Identifier, String, Number,
    // Keywords
    And, Or, If, Else, While, For, Fn, Return, Let, True, False, Nil, Break, Continue,

    EndOfFile
};

struct Token {
    TokenType type = TokenType::EndOfFile;
    std::string lexeme;      // exact source text
    std::string stringValue; // decoded value for String tokens
    double numberValue = 0.0;
    int line = 1;
};

} // namespace minilang
