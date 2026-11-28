#include "orbit/ast.hpp"
#include <algorithm>
#include <ostream>

namespace orbit {
namespace {
std::size_t matching(const std::vector<Token>& t, std::size_t open, TokenKind left, TokenKind right) {
    std::size_t depth = 0;
    for (std::size_t i = open; i < t.size(); ++i) {
        if (t[i].kind == left) {
            ++depth;
        } else if (t[i].kind == right) {
            if (depth == 0) return i;
            --depth;
            if (depth == 0) return i;
        }
    }
    return t.empty() ? 0 : t.size() - 1;
}

AstNode buildBlockNode(const std::vector<Token>& tokens, std::size_t open, std::size_t close) {
    AstNode block; block.kind = AstNodeKind::Block; block.firstToken = open;
    block.lastToken = close; block.location = tokens[open].location;
    std::size_t i = open + 1;
    while (i < close) {
        // Match arms may be separated by commas or semicolons after their
        // braced bodies. These separators are not standalone statements.
        if (tokens[i].kind == TokenKind::Comma || tokens[i].kind == TokenKind::Semicolon) {
            ++i;
            continue;
        }
        const std::size_t begin = i;
        AstNode statement; statement.kind = AstNodeKind::Statement;
        statement.firstToken = begin; statement.location = tokens[begin].location;
        std::size_t j = i; unsigned parens = 0, brackets = 0;
        while (j < close) {
            const auto kind = tokens[j].kind;
            if (kind == TokenKind::LeftParen) ++parens;
            else if (kind == TokenKind::RightParen && parens) --parens;
            else if (kind == TokenKind::LeftBracket) ++brackets;
            else if (kind == TokenKind::RightBracket && brackets) --brackets;
            if (kind == TokenKind::LeftBrace && parens == 0 && brackets == 0) {
                // A type-name followed by '{' is a struct initializer, not a
                // statement body. Keep scanning through it so the declaration
                // remains one AST statement.
                const bool structInitializer = j > begin && tokens[j - 1].kind == TokenKind::Identifier;
                if (structInitializer) {
                    j = std::min(matching(tokens, j, TokenKind::LeftBrace, TokenKind::RightBrace) + 1, close);
                    continue;
                }
                const auto bodyEnd = matching(tokens, j, TokenKind::LeftBrace, TokenKind::RightBrace);
                statement.children.push_back(buildBlockNode(tokens, j, std::min(bodyEnd, close)));
                j = std::min(bodyEnd + 1, close);
                if (j < close && tokens[j].kind == TokenKind::KwElse) { ++j; continue; }
                break;
            }
            if (kind == TokenKind::Semicolon && parens == 0 && brackets == 0) { ++j; break; }
            ++j;
        }
        if (j <= begin) ++j;
        statement.lastToken = j - 1;
        if (statement.children.empty() && statement.lastToken >= statement.firstToken) {
            AstNode expression; expression.kind = AstNodeKind::Expression;
            expression.firstToken = statement.firstToken; expression.lastToken = statement.lastToken;
            expression.location = statement.location;
            statement.children.push_back(std::move(expression));
        }
        block.children.push_back(std::move(statement));
        i = j;
    }
    return block;
}

void jsonString(std::ostream& out, const std::string& s) {
    out << '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out << "\\\""; break; case '\\': out << "\\\\"; break;
        case '\n': out << "\\n"; break; case '\r': out << "\\r"; break; case '\t': out << "\\t"; break;
        default: if (c < 0x20) out << ' '; else out << static_cast<char>(c);
        }
    }
    out << '"';
}
}

const char* astNodeKindName(AstNodeKind k) noexcept {
    switch (k) {
    case AstNodeKind::Program: return "Program";
    case AstNodeKind::ImportDeclaration: return "ImportDeclaration";
    case AstNodeKind::FunctionDeclaration: return "FunctionDeclaration";
    case AstNodeKind::StructDeclaration: return "StructDeclaration";
    case AstNodeKind::EnumDeclaration: return "EnumDeclaration";
    case AstNodeKind::Block: return "Block";
    case AstNodeKind::Statement: return "Statement";
    case AstNodeKind::Expression: return "Expression";
    }
    return "Unknown";
}

AstNode AstBuilder::build() const {
    AstNode root; root.kind = AstNodeKind::Program;
    if (tokens_.empty()) return root;
    root.firstToken = 0; root.lastToken = tokens_.size() - 1;
    root.location = tokens_.front().location;
    std::size_t i = 0;
    while (i < tokens_.size() && tokens_[i].kind != TokenKind::EndOfFile) {
        const std::size_t begin = i;
        AstNode node; node.firstToken = begin; node.location = tokens_[i].location;
        switch (tokens_[i].kind) {
        case TokenKind::KwImport: node.kind = AstNodeKind::ImportDeclaration; break;
        case TokenKind::KwFn: node.kind = AstNodeKind::FunctionDeclaration; break;
        case TokenKind::KwStruct: node.kind = AstNodeKind::StructDeclaration; break;
        case TokenKind::KwEnum: node.kind = AstNodeKind::EnumDeclaration; break;
        default: node.kind = AstNodeKind::Statement; break;
        }
        if (i + 1 < tokens_.size() && tokens_[i + 1].kind == TokenKind::Identifier) {
            node.name = tokens_[i + 1].lexeme;
            if (node.kind == AstNodeKind::ImportDeclaration) {
                std::size_t part = i + 2;
                while (part + 1 < tokens_.size() && tokens_[part].kind == TokenKind::Dot &&
                       tokens_[part + 1].kind == TokenKind::Identifier) {
                    node.name += "." + tokens_[part + 1].lexeme;
                    part += 2;
                }
            }
        }
        std::size_t end = i;
        bool foundBody = false;
        for (; end < tokens_.size() && tokens_[end].kind != TokenKind::EndOfFile; ++end) {
            if (tokens_[end].kind == TokenKind::LeftBrace) {
                const auto close = matching(tokens_, end, TokenKind::LeftBrace, TokenKind::RightBrace);
                if (node.kind == AstNodeKind::FunctionDeclaration || node.kind == AstNodeKind::StructDeclaration ||
                    node.kind == AstNodeKind::EnumDeclaration) {
                    node.children.push_back(buildBlockNode(tokens_, end, close));
                }
                end = close; foundBody = true;
                if (node.kind == AstNodeKind::FunctionDeclaration || node.kind == AstNodeKind::StructDeclaration ||
                    node.kind == AstNodeKind::EnumDeclaration) break;
            }
            if (tokens_[end].kind == TokenKind::Semicolon) break;
        }
        if (end >= tokens_.size() || tokens_[end].kind == TokenKind::EndOfFile) end = tokens_.size() - 1;
        node.lastToken = end;
        root.children.push_back(std::move(node));
        i = end + 1;
        (void)foundBody;
    }
    return root;
}

void writeAstJson(const AstNode& n, const std::vector<Token>& tokens, std::ostream& out, unsigned depth) {
    const std::string pad(depth * 2, ' ');
    out << pad << "{\n" << pad << "  \"kind\": "; jsonString(out, astNodeKindName(n.kind));
    out << ",\n" << pad << "  \"name\": "; jsonString(out, n.name);
    out << ",\n" << pad << "  \"location\": {\"line\": " << n.location.line
        << ", \"column\": " << n.location.column << ", \"file\": ";
    jsonString(out, n.location.sourceFile); out << "},\n";
    out << pad << "  \"tokenRange\": [" << n.firstToken << ", " << n.lastToken << "],\n";
    out << pad << "  \"source\": ";
    std::string source;
    if (!tokens.empty() && n.firstToken < tokens.size() && n.lastToken < tokens.size()) {
        for (std::size_t i = n.firstToken; i <= n.lastToken; ++i) {
            if (!source.empty()) source += ' ';
            source += tokens[i].lexeme;
        }
    }
    jsonString(out, source); out << ",\n" << pad << "  \"children\": [";
    if (!n.children.empty()) out << '\n';
    for (std::size_t i = 0; i < n.children.size(); ++i) {
        writeAstJson(n.children[i], tokens, out, depth + 2);
        out << (i + 1 == n.children.size() ? "\n" : ",\n");
    }
    if (!n.children.empty()) out << pad << "  ";
    out << "]\n" << pad << "}";
}
} // namespace orbit
