#include "orbit/parser.hpp"

namespace orbit {

Parser::Parser(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics)
    : tokens_(tokens), diagnostics_(diagnostics) {}

const Token& Parser::peek() const {
    static const Token eof{TokenKind::EndOfFile, "", {0, 1, 1}};
    return current_ < tokens_.size() ? tokens_[current_] : eof;
}

const Token& Parser::previous() const {
    static const Token start{TokenKind::EndOfFile, "", {0, 1, 1}};
    return current_ > 0 && current_ - 1 < tokens_.size() ? tokens_[current_ - 1] : start;
}

const Token& Parser::lookAhead(std::size_t distance) const {
    static const Token eof{TokenKind::EndOfFile, "", {0, 1, 1}};
    const auto index = current_ + distance;
    return index < tokens_.size() ? tokens_[index] : eof;
}

bool Parser::isAtEnd() const { return peek().kind == TokenKind::EndOfFile; }

const Token& Parser::advance() {
    if (!isAtEnd() && current_ < tokens_.size()) ++current_;
    return previous();
}

bool Parser::check(TokenKind kind) const { return peek().kind == kind; }

bool Parser::match(TokenKind kind) {
    if (!check(kind)) return false;
    advance();
    return true;
}

bool Parser::consume(TokenKind kind, const char* message) {
    if (check(kind)) {
        advance();
        return true;
    }
    diagnostics_.report(peek().location, message);
    return false;
}

bool Parser::parse() {
    while (!isAtEnd()) {
        const auto before = current_;
        declaration();
        if (current_ == before && !isAtEnd()) advance();
    }
    return !diagnostics_.hasErrors();
}

void Parser::declaration() {
    if (match(TokenKind::KwImport)) { importDeclaration(); return; }
    if (match(TokenKind::KwStruct)) { structDeclaration(); return; }
    if (match(TokenKind::KwEnum)) { enumDeclaration(); return; }
    if (match(TokenKind::KwFn)) { functionDeclaration(); return; }

    diagnostics_.report(peek().location,
        "expected top-level declaration ('import', 'struct', 'enum' or 'fn')");
    synchronize();
}

void Parser::importDeclaration() {
    if (!consume(TokenKind::Identifier, "expected module name after 'import'")) {
        synchronize();
        return;
    }
    while (match(TokenKind::Dot)) {
        if (!consume(TokenKind::Identifier, "expected module component after '.'")) break;
    }
    consume(TokenKind::Semicolon, "expected ';' after import");
}

bool Parser::typeName() {
    if (match(TokenKind::Identifier) || match(TokenKind::KwInt) ||
        match(TokenKind::KwFloat) || match(TokenKind::KwBool) ||
        match(TokenKind::KwString) || match(TokenKind::KwChar) ||
        match(TokenKind::KwVoid)) return true;
    diagnostics_.report(peek().location, "expected type name");
    return false;
}

void Parser::structDeclaration() {
    if (!check(TokenKind::Identifier)) {
        consume(TokenKind::Identifier, "expected structure name");
        synchronize();
        return;
    }
    const Token typeToken = advance();
    if (!declaredTypes_.insert(typeToken.lexeme).second)
        diagnostics_.report(typeToken.location, "type '" + typeToken.lexeme + "' is already declared");
    if (!consume(TokenKind::LeftBrace, "expected '{' after structure name")) {
        synchronize();
        return;
    }

    std::unordered_set<std::string> fields;
    while (!check(TokenKind::RightBrace) && !isAtEnd()) {
        if (!check(TokenKind::Identifier)) {
            const auto beforeSync = current_;
            diagnostics_.report(peek().location, "expected field name");
            synchronizeStatement();
            if (check(TokenKind::RightBrace) || isAtEnd()) break;
            // Statement-boundary recovery can intentionally leave the cursor
            // untouched. Inside a type body that token cannot start a field,
            // so force progress instead of repeating the same diagnostic.
            if (current_ == beforeSync) advance();
            continue;
        }
        const Token field = advance();
        if (!fields.insert(field.lexeme).second)
            diagnostics_.report(field.location, "duplicate structure field '" + field.lexeme + "'");
        if (!consume(TokenKind::Colon, "expected ':' after field name")) {
            const auto beforeSync = current_;
            synchronizeStatement();
            if (current_ == beforeSync && !check(TokenKind::RightBrace) && !isAtEnd()) advance();
            continue;
        }
        if (!typeName()) {
            const auto beforeSync = current_;
            synchronizeStatement();
            if (current_ == beforeSync && !check(TokenKind::RightBrace) && !isAtEnd()) advance();
            continue;
        }
        if (!match(TokenKind::Comma) && !match(TokenKind::Semicolon) && !check(TokenKind::RightBrace)) {
            diagnostics_.report(peek().location, "expected ',' or ';' after structure field");
            const auto beforeSync = current_;
            synchronizeStatement();
            if (current_ == beforeSync && !check(TokenKind::RightBrace) && !isAtEnd()) advance();
        }
    }
    consume(TokenKind::RightBrace, "expected '}' after structure fields");
}

void Parser::enumDeclaration() {
    if (!check(TokenKind::Identifier)) {
        consume(TokenKind::Identifier, "expected enum name");
        synchronize();
        return;
    }
    const Token typeToken = advance();
    if (!declaredTypes_.insert(typeToken.lexeme).second)
        diagnostics_.report(typeToken.location, "type '" + typeToken.lexeme + "' is already declared");
    if (!consume(TokenKind::LeftBrace, "expected '{' after enum name")) {
        synchronize();
        return;
    }

    std::unordered_set<std::string> variants;
    while (!check(TokenKind::RightBrace) && !isAtEnd()) {
        if (!check(TokenKind::Identifier)) {
            const auto beforeSync = current_;
            diagnostics_.report(peek().location, "expected enum variant name");
            synchronizeStatement();
            if (check(TokenKind::RightBrace) || isAtEnd()) break;
            if (current_ == beforeSync) advance();
            continue;
        }
        const Token variant = advance();
        if (!variants.insert(variant.lexeme).second)
            diagnostics_.report(variant.location, "duplicate enum variant '" + variant.lexeme + "'");
        if (!match(TokenKind::Comma) && !match(TokenKind::Semicolon) && !check(TokenKind::RightBrace)) {
            diagnostics_.report(peek().location, "expected ',' or ';' after enum variant");
            const auto beforeSync = current_;
            synchronizeStatement();
            if (current_ == beforeSync && !check(TokenKind::RightBrace) && !isAtEnd()) advance();
        }
    }
    consume(TokenKind::RightBrace, "expected '}' after enum variants");
}

void Parser::functionDeclaration() {
    if (!consume(TokenKind::Identifier, "expected function name")) {
        synchronize();
        return;
    }
    consume(TokenKind::LeftParen, "expected '(' after function name");

    std::unordered_set<std::string> parameters;
    if (!check(TokenKind::RightParen) && !isAtEnd()) {
        do {
            if (!check(TokenKind::Identifier)) {
                consume(TokenKind::Identifier, "expected parameter name");
                break;
            }
            const Token parameter = advance();
            if (!parameters.insert(parameter.lexeme).second)
                diagnostics_.report(parameter.location, "duplicate parameter '" + parameter.lexeme + "'");
            consume(TokenKind::Colon, "expected ':' after parameter name");
            typeName();
        } while (match(TokenKind::Comma));
    }
    consume(TokenKind::RightParen, "expected ')' after parameters");
    if (match(TokenKind::Arrow)) typeName();

    if (consume(TokenKind::LeftBrace, "expected function body")) block();
    else synchronize();
}

void Parser::block() {
    while (!check(TokenKind::RightBrace) && !isAtEnd()) {
        const auto before = current_;
        statement();
        if (current_ == before && !isAtEnd()) advance();
    }
    consume(TokenKind::RightBrace, "expected '}' after block");
}

void Parser::variableDeclaration(bool consumeSemicolon) {
    if (!consume(TokenKind::Identifier, "expected variable name")) {
        synchronizeStatement();
        return;
    }
    if (match(TokenKind::Colon)) typeName();
    if (!consume(TokenKind::Equal, "expected '=' and an initializer")) {
        if (consumeSemicolon) synchronizeStatement();
        return;
    }
    if (!expression()) {
        synchronizeStatement();
        return;
    }
    if (consumeSemicolon) consume(TokenKind::Semicolon, "expected ';' after variable declaration");
}

void Parser::matchStatement() {
    consume(TokenKind::LeftParen, "expected '(' after match");
    if (!expression()) diagnostics_.report(peek().location, "expected match value expression");
    consume(TokenKind::RightParen, "expected ')' after match value");
    if (!consume(TokenKind::LeftBrace, "expected '{' before match arms")) { synchronizeStatement(); return; }

    std::unordered_set<std::string> patterns;
    bool hasDefault = false;
    std::size_t armCount = 0;
    while (!check(TokenKind::RightBrace) && !isAtEnd()) {
        const Token pattern = peek();
        std::string key;
        if (match(TokenKind::Minus)) {
            if (!consume(TokenKind::Integer, "expected integer after '-' in match pattern")) { synchronizeStatement(); continue; }
            key = "int:-" + previous().lexeme;
        } else if (match(TokenKind::Integer)) key = "int:" + pattern.lexeme;
        else if (match(TokenKind::String)) key = "string:" + pattern.lexeme;
        else if (check(TokenKind::Identifier) && peek().lexeme == "_") {
            advance(); key = "default";
            if (hasDefault) diagnostics_.report(pattern.location, "duplicate default match arm '_' ");
            hasDefault = true;
        } else {
            diagnostics_.report(peek().location, "match arm must use an integer, string, or '_' pattern");
            synchronizeStatement();
            if (!check(TokenKind::RightBrace) && !isAtEnd()) advance();
            continue;
        }
        if (key != "default" && !patterns.insert(key).second)
            diagnostics_.report(pattern.location, "duplicate match pattern '" + pattern.lexeme + "'");
        if (hasDefault && key != "default")
            diagnostics_.report(pattern.location, "default match arm '_' must be the last arm");
        consume(TokenKind::FatArrow, "expected '=>' after match pattern");
        if (!consume(TokenKind::LeftBrace, "match arm body must be a block")) {
            const auto beforeSync = current_;
            synchronizeStatement();
            if (current_ == beforeSync && !check(TokenKind::RightBrace) && !isAtEnd()) advance();
            continue;
        }
        block();
        ++armCount;
        match(TokenKind::Comma);
        match(TokenKind::Semicolon);
    }
    if (armCount == 0) diagnostics_.report(peek().location, "match must contain at least one arm");
    consume(TokenKind::RightBrace, "expected '}' after match arms");
}

void Parser::statement() {
    if (match(TokenKind::LeftBrace)) { block(); return; }

    if (match(TokenKind::KwLet) || match(TokenKind::KwVar) || match(TokenKind::KwConst)) {
        variableDeclaration();
        return;
    }

    if (match(TokenKind::KwReturn)) {
        if (!check(TokenKind::Semicolon) && !check(TokenKind::RightBrace) && !isAtEnd()) expression();
        consume(TokenKind::Semicolon, "expected ';' after return");
        return;
    }

    if (match(TokenKind::KwBreak) || match(TokenKind::KwContinue)) {
        consume(TokenKind::Semicolon, "expected ';' after loop control statement");
        return;
    }

    if (match(TokenKind::KwLoop)) { statement(); return; }

    if (match(TokenKind::KwMatch)) { matchStatement(); return; }

    if (match(TokenKind::KwIf) || match(TokenKind::KwWhile)) {
        const bool isIf = previous().kind == TokenKind::KwIf;
        consume(TokenKind::LeftParen, "expected '(' after condition keyword");
        if (check(TokenKind::RightParen) || isAtEnd()) {
            diagnostics_.report(peek().location, "expected condition expression");
        } else {
            expression();
        }
        consume(TokenKind::RightParen, "expected ')' after condition");
        statement();
        if (isIf && match(TokenKind::KwElse)) statement();
        return;
    }

    if (match(TokenKind::KwFor)) {
        consume(TokenKind::LeftParen, "expected '(' after for");

        // REV8: for-in iteration. The word `in` remains an ordinary identifier
        // everywhere else, preserving compatibility with existing programs.
        if (check(TokenKind::Identifier) && lookAhead(1).kind == TokenKind::Identifier &&
            lookAhead(1).lexeme == "in") {
            advance(); // iteration variable
            advance(); // in
            if (!expression())
                diagnostics_.report(peek().location, "expected an array or string expression after 'in'");
            consume(TokenKind::RightParen, "expected ')' after for-in iterable");
            statement();
            return;
        }

        // Existing C-style for loop remains supported unchanged.
        if (match(TokenKind::KwLet) || match(TokenKind::KwVar)) {
            variableDeclaration();
        } else if (!match(TokenKind::Semicolon)) {
            if (!expression()) {
                synchronizeStatement();
            } else {
                consume(TokenKind::Semicolon, "expected ';' after for initializer");
            }
        }

        if (!check(TokenKind::Semicolon) && !isAtEnd()) expression();
        consume(TokenKind::Semicolon, "expected ';' after for condition");
        if (!check(TokenKind::RightParen) && !isAtEnd()) expression();
        consume(TokenKind::RightParen, "expected ')' after for clauses");
        statement();
        return;
    }

    if (match(TokenKind::Semicolon)) return;
    if (!expression()) {
        synchronizeStatement();
        return;
    }
    consume(TokenKind::Semicolon, "expected ';' after expression");
}

bool Parser::expression() { return assignment(); }

bool Parser::isAssignmentTarget(std::size_t begin, std::size_t end) const {
    if (begin >= end || tokens_[begin].kind != TokenKind::Identifier) return false;
    std::size_t i = begin + 1;
    while (i < end) {
        if (tokens_[i].kind == TokenKind::Dot) {
            if (i + 1 >= end || tokens_[i + 1].kind != TokenKind::Identifier) return false;
            i += 2;
        } else if (tokens_[i].kind == TokenKind::LeftBracket) {
            int depth = 1;
            ++i;
            while (i < end && depth > 0) {
                if (tokens_[i].kind == TokenKind::LeftBracket) ++depth;
                else if (tokens_[i].kind == TokenKind::RightBracket) --depth;
                ++i;
            }
            if (depth != 0) return false;
        } else {
            return false;
        }
    }
    return true;
}

bool Parser::assignment() {
    const auto begin = current_;
    if (!logicalOr()) return false;
    if (check(TokenKind::Equal) || check(TokenKind::PlusEqual) || check(TokenKind::MinusEqual) ||
        check(TokenKind::StarEqual) || check(TokenKind::SlashEqual)) {
        const auto end = current_;
        if (!isAssignmentTarget(begin, end))
            diagnostics_.report(tokens_[begin].location, "invalid assignment target");
        advance();
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!assignment()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after assignment operator");
            return false;
        }
    }
    return true;
}

bool Parser::logicalOr() {
    if (!logicalAnd()) return false;
    while (match(TokenKind::OrOr)) {
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!logicalAnd()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after '||'");
            return false;
        }
    }
    return true;
}

bool Parser::logicalAnd() {
    if (!equality()) return false;
    while (match(TokenKind::AndAnd)) {
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!equality()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after '&&'");
            return false;
        }
    }
    return true;
}

bool Parser::equality() {
    if (!comparison()) return false;
    while (match(TokenKind::EqualEqual) || match(TokenKind::BangEqual)) {
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!comparison()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after equality operator");
            return false;
        }
    }
    return true;
}

bool Parser::comparison() {
    if (!term()) return false;
    while (match(TokenKind::Less) || match(TokenKind::LessEqual) ||
           match(TokenKind::Greater) || match(TokenKind::GreaterEqual)) {
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!term()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after comparison operator");
            return false;
        }
    }
    return true;
}

bool Parser::term() {
    if (!factor()) return false;
    while (match(TokenKind::Plus) || match(TokenKind::Minus)) {
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!factor()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after additive operator");
            return false;
        }
    }
    return true;
}

bool Parser::factor() {
    if (!unary()) return false;
    while (match(TokenKind::Star) || match(TokenKind::Slash) || match(TokenKind::Percent)) {
        const auto errorsBefore = diagnostics_.diagnostics().size();
        if (!unary()) {
            if (diagnostics_.diagnostics().size() == errorsBefore)
                diagnostics_.report(peek().location, "expected expression after multiplicative operator");
            return false;
        }
    }
    return true;
}

bool Parser::unary() {
    if (match(TokenKind::Bang) || match(TokenKind::Minus)) return unary();
    return postfix();
}

bool Parser::argumentList(TokenKind closing, const char* closingMessage) {
    if (!check(closing)) {
        do {
            const auto errorsBefore = diagnostics_.diagnostics().size();
            if (!expression()) {
                if (diagnostics_.diagnostics().size() == errorsBefore)
                    diagnostics_.report(peek().location, "expected argument expression");
                return false;
            }
        } while (match(TokenKind::Comma));
    }
    return consume(closing, closingMessage);
}

bool Parser::postfix() {
    if (!primary()) return false;
    for (;;) {
        if (match(TokenKind::LeftParen)) {
            if (!argumentList(TokenKind::RightParen, "expected ')' after arguments")) return false;
        } else if (match(TokenKind::Dot)) {
            if (!consume(TokenKind::Identifier, "expected member name after '.'")) return false;
        } else if (match(TokenKind::LeftBracket)) {
            const auto errorsBefore = diagnostics_.diagnostics().size();
            if (!expression()) {
                if (diagnostics_.diagnostics().size() == errorsBefore)
                    diagnostics_.report(peek().location, "expected array index expression");
                return false;
            }
            if (!consume(TokenKind::RightBracket, "expected ']' after array index")) return false;
        } else {
            break;
        }
    }
    return true;
}

bool Parser::primary() {
    if (match(TokenKind::Integer) || match(TokenKind::Float) || match(TokenKind::String) ||
        match(TokenKind::KwTrue) || match(TokenKind::KwFalse)) return true;

    if (match(TokenKind::Identifier)) {
        if (match(TokenKind::LeftBrace)) {
            std::unordered_set<std::string> fields;
            if (!check(TokenKind::RightBrace)) {
                do {
                    if (!check(TokenKind::Identifier)) {
                        diagnostics_.report(peek().location, "expected field name in structure initializer");
                        return false;
                    }
                    const Token field = advance();
                    if (!fields.insert(field.lexeme).second)
                        diagnostics_.report(field.location, "duplicate field '" + field.lexeme + "' in structure initializer");
                    if (!consume(TokenKind::Colon, "expected ':' after structure initializer field")) return false;
                    const auto errorsBefore = diagnostics_.diagnostics().size();
                    if (!expression()) {
                        if (diagnostics_.diagnostics().size() == errorsBefore)
                            diagnostics_.report(peek().location, "expected value for structure field");
                        return false;
                    }
                } while (match(TokenKind::Comma));
            }
            if (!consume(TokenKind::RightBrace, "expected '}' after structure initializer")) return false;
        }
        return true;
    }

    if (match(TokenKind::LeftParen)) {
        if (!expression()) {
            return false;
        }
        return consume(TokenKind::RightParen, "expected ')' after expression");
    }

    if (match(TokenKind::LeftBracket)) {
        if (!check(TokenKind::RightBracket)) {
            do {
                if (!expression()) {
                    return false;
                }
            } while (match(TokenKind::Comma));
        }
        return consume(TokenKind::RightBracket, "expected ']' after array literal");
    }

    diagnostics_.report(peek().location, "expected expression");
    return false;
}

void Parser::synchronizeStatement() {
    while (!isAtEnd() && !check(TokenKind::RightBrace)) {
        if (previous().kind == TokenKind::Semicolon) return;
        if (check(TokenKind::KwLet) || check(TokenKind::KwVar) || check(TokenKind::KwConst) ||
            check(TokenKind::KwReturn) || check(TokenKind::KwIf) || check(TokenKind::KwWhile) ||
            check(TokenKind::KwFor) || check(TokenKind::KwLoop) || check(TokenKind::KwMatch) || check(TokenKind::KwBreak) ||
            check(TokenKind::KwContinue)) return;
        advance();
    }
}

void Parser::synchronize() {
    while (!isAtEnd()) {
        if (previous().kind == TokenKind::Semicolon) return;
        if (check(TokenKind::KwFn) || check(TokenKind::KwImport) ||
            check(TokenKind::KwStruct) || check(TokenKind::KwEnum)) return;
        advance();
    }
}

} // namespace orbit
