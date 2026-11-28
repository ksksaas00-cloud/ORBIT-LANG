#pragma once
#include "orbit/diagnostic.hpp"
#include "orbit/token.hpp"
#include <string>
#include <vector>

namespace orbit {
class Lexer {
public:
    Lexer(std::string source, DiagnosticEngine& diagnostics, std::string sourceFile = {});
    std::vector<Token> scanTokens();
private:
    std::string source_;
    DiagnosticEngine& diagnostics_;
    std::string sourceFile_;
    std::vector<Token> tokens_;
    bool scanned_{false};
    std::size_t start_{0}, current_{0}, line_{1}, column_{1}, startLine_{1}, startColumn_{1};
    bool isAtEnd() const;
    char advance();
    bool match(char expected);
    char peek() const;
    char peekNext() const;
    void add(TokenKind kind);
    void scanToken();
    void identifier();
    void number();
    void string();
    void skipWhitespaceAndComments();
};
}
