#include "lexer/Lexer.hpp"

#include "core/ScriptError.hpp"

#include <cctype>
#include <unordered_map>
#include <utility>

namespace minilang {

namespace {

const std::unordered_map<std::string, TokenType>& keywords() {
    static const std::unordered_map<std::string, TokenType> table{
        {"and", TokenType::And},       {"or", TokenType::Or},         {"if", TokenType::If},
        {"else", TokenType::Else},     {"while", TokenType::While},   {"for", TokenType::For},
        {"fn", TokenType::Fn},         {"return", TokenType::Return}, {"let", TokenType::Let},
        {"true", TokenType::True},     {"false", TokenType::False},   {"nil", TokenType::Nil},
        {"break", TokenType::Break},   {"continue", TokenType::Continue},
    };
    return table;
}

bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_'; }
bool isIdentPart(char c) { return isIdentStart(c) || isDigit(c); }

} // namespace

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

std::vector<Token> Lexer::scanTokens() {
    tokens_.clear();
    start_ = current_ = 0;
    line_ = 1;

    while (!isAtEnd()) {
        start_ = current_;
        scanToken();
    }

    Token eof;
    eof.type = TokenType::EndOfFile;
    eof.line = line_;
    tokens_.push_back(eof);
    return tokens_;
}

void Lexer::scanToken() {
    const char c = advance();
    switch (c) {
        case '(': addToken(TokenType::LeftParen); break;
        case ')': addToken(TokenType::RightParen); break;
        case '{': addToken(TokenType::LeftBrace); break;
        case '}': addToken(TokenType::RightBrace); break;
        case '[': addToken(TokenType::LeftBracket); break;
        case ']': addToken(TokenType::RightBracket); break;
        case ',': addToken(TokenType::Comma); break;
        case ';': addToken(TokenType::Semicolon); break;
        case '+': addToken(TokenType::Plus); break;
        case '-': addToken(TokenType::Minus); break;
        case '*': addToken(TokenType::Star); break;
        case '%': addToken(TokenType::Percent); break;
        case '!': addToken(match('=') ? TokenType::BangEqual : TokenType::Bang); break;
        case '=': addToken(match('=') ? TokenType::EqualEqual : TokenType::Equal); break;
        case '<': addToken(match('=') ? TokenType::LessEqual : TokenType::Less); break;
        case '>': addToken(match('=') ? TokenType::GreaterEqual : TokenType::Greater); break;
        case '&':
            if (!match('&')) {
                throw ScriptError(ErrorKind::Syntax, line_, "Unexpected character '&' (did you mean '&&'?)");
            }
            addToken(TokenType::And);
            break;
        case '|':
            if (!match('|')) {
                throw ScriptError(ErrorKind::Syntax, line_, "Unexpected character '|' (did you mean '||'?)");
            }
            addToken(TokenType::Or);
            break;
        case '/':
            if (match('/')) {
                while (peek() != '\n' && !isAtEnd()) {
                    advance();
                }
            } else if (match('*')) {
                skipBlockComment();
            } else {
                addToken(TokenType::Slash);
            }
            break;
        case ' ':
        case '\r':
        case '\t':
            break;
        case '\n':
            ++line_;
            break;
        case '"':
        case '\'':
            scanString(c);
            break;
        default:
            if (isDigit(c)) {
                scanNumber();
            } else if (isIdentStart(c)) {
                scanIdentifier();
            } else {
                throw ScriptError(ErrorKind::Syntax, line_, std::string("Unexpected character '") + c + "'");
            }
    }
}

void Lexer::skipBlockComment() {
    const int startLine = line_;
    while (!isAtEnd()) {
        if (peek() == '*' && peekNext() == '/') {
            advance();
            advance();
            return;
        }
        if (advance() == '\n') {
            ++line_;
        }
    }
    throw ScriptError(ErrorKind::Syntax, startLine, "Unterminated block comment");
}

void Lexer::scanString(char quote) {
    const int startLine = line_;
    std::string value;

    while (!isAtEnd() && peek() != quote) {
        const char c = advance();
        if (c == '\n') {
            ++line_;
        }
        if (c != '\\') {
            value += c;
            continue;
        }
        if (isAtEnd()) {
            break;
        }
        const char escaped = advance();
        switch (escaped) {
            case 'n': value += '\n'; break;
            case 't': value += '\t'; break;
            case 'r': value += '\r'; break;
            case '\\': value += '\\'; break;
            case '"': value += '"'; break;
            case '\'': value += '\''; break;
            default:
                throw ScriptError(ErrorKind::Syntax, line_,
                                  std::string("Invalid escape sequence '\\") + escaped + "'");
        }
    }

    if (isAtEnd()) {
        throw ScriptError(ErrorKind::Syntax, startLine, "Unterminated string");
    }
    advance(); // closing quote

    Token token;
    token.type = TokenType::String;
    token.lexeme = source_.substr(start_, current_ - start_);
    token.stringValue = std::move(value);
    token.line = startLine;
    tokens_.push_back(std::move(token));
}

void Lexer::scanNumber() {
    while (isDigit(peek())) {
        advance();
    }
    if (peek() == '.' && isDigit(peekNext())) {
        advance();
        while (isDigit(peek())) {
            advance();
        }
    }
    // Optional exponent: 1e3, 2.5E-4
    if (peek() == 'e' || peek() == 'E') {
        const bool signedExponent = (peekNext() == '+' || peekNext() == '-') && current_ + 2 < source_.size() &&
                                    isDigit(source_[current_ + 2]);
        if (isDigit(peekNext()) || signedExponent) {
            advance(); // e
            if (signedExponent) advance();
            while (isDigit(peek())) {
                advance();
            }
        }
    }

    Token token;
    token.type = TokenType::Number;
    token.lexeme = source_.substr(start_, current_ - start_);
    token.numberValue = std::stod(token.lexeme);
    token.line = line_;
    tokens_.push_back(std::move(token));
}

void Lexer::scanIdentifier() {
    while (isIdentPart(peek())) {
        advance();
    }
    const std::string text = source_.substr(start_, current_ - start_);
    const auto it = keywords().find(text);
    addToken(it == keywords().end() ? TokenType::Identifier : it->second);
}

char Lexer::advance() { return source_[current_++]; }

bool Lexer::match(char expected) {
    if (isAtEnd() || source_[current_] != expected) {
        return false;
    }
    ++current_;
    return true;
}

char Lexer::peek() const { return isAtEnd() ? '\0' : source_[current_]; }

char Lexer::peekNext() const { return current_ + 1 >= source_.size() ? '\0' : source_[current_ + 1]; }

bool Lexer::isAtEnd() const { return current_ >= source_.size(); }

void Lexer::addToken(TokenType type) {
    Token token;
    token.type = type;
    token.lexeme = source_.substr(start_, current_ - start_);
    token.line = line_;
    tokens_.push_back(std::move(token));
}

} // namespace minilang
