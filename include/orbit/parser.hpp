#pragma once

#include "orbit/diagnostic.hpp"
#include "orbit/token.hpp"

#include <string>
#include <unordered_set>
#include <vector>

namespace orbit {
// Recursive-descent syntax validator. The token stream remains unchanged for
// the semantic analyzer and interpreter, which consume the same source tokens.
class Parser {
public:
    Parser(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics);
    bool parse();

private:
    const std::vector<Token>& tokens_;
    DiagnosticEngine& diagnostics_;
    std::size_t current_{0};
    std::unordered_set<std::string> declaredTypes_;

    const Token& peek() const;
    const Token& previous() const;
    const Token& lookAhead(std::size_t distance) const;
    bool isAtEnd() const;
    const Token& advance();
    bool check(TokenKind kind) const;
    bool match(TokenKind kind);
    bool consume(TokenKind kind, const char* message);
    void synchronize();
    void synchronizeStatement();

    void declaration();
    void functionDeclaration();
    void importDeclaration();
    void structDeclaration();
    void enumDeclaration();
    bool typeName();
    void block();
    void statement();
    void variableDeclaration(bool consumeSemicolon = true);
    void matchStatement();

    bool expression();
    bool assignment();
    bool logicalOr();
    bool logicalAnd();
    bool equality();
    bool comparison();
    bool term();
    bool factor();
    bool unary();
    bool postfix();
    bool primary();
    bool argumentList(TokenKind closing, const char* closingMessage);
    bool isAssignmentTarget(std::size_t begin, std::size_t end) const;
};
}
