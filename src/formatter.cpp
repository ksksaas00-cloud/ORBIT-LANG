#include "orbit/formatter.hpp"
#include <algorithm>
#include <cctype>

namespace orbit {
namespace {
bool word(TokenKind k) { return k == TokenKind::Identifier || k == TokenKind::Integer || k == TokenKind::Float ||
    k == TokenKind::String || (k >= TokenKind::KwImport && k <= TokenKind::KwVoid); }
bool binary(TokenKind k) { return k == TokenKind::Plus || k == TokenKind::Minus || k == TokenKind::Star ||
    k == TokenKind::Slash || k == TokenKind::Percent || k == TokenKind::Equal || k == TokenKind::PlusEqual ||
    k == TokenKind::MinusEqual || k == TokenKind::StarEqual || k == TokenKind::SlashEqual ||
    k == TokenKind::EqualEqual || k == TokenKind::BangEqual || k == TokenKind::Less || k == TokenKind::LessEqual ||
    k == TokenKind::Greater || k == TokenKind::GreaterEqual || k == TokenKind::AndAnd || k == TokenKind::OrOr ||
    k == TokenKind::Arrow || k == TokenKind::FatArrow; }
}
std::string formatSource(const std::string& source, const std::vector<Token>& tokens, unsigned indentWidth) {
    if (tokens.empty()) return source;
    indentWidth = std::clamp(indentWidth, 1u, 8u);
    std::string out; unsigned depth = 0; unsigned parenDepth = 0; bool lineStart = true;
    auto indent = [&] { if (lineStart) { out.append(depth * indentWidth, ' '); lineStart = false; } };
    auto newline = [&] { while (!out.empty() && out.back() == ' ') out.pop_back(); if (out.empty() || out.back() != '\n') out.push_back('\n'); lineStart = true; };
    auto space = [&] { if (!lineStart && !out.empty() && out.back() != ' ' && out.back() != '\n') out.push_back(' '); };
    std::size_t previousEnd = 0; TokenKind prev = TokenKind::EndOfFile;
    for (const auto& t : tokens) {
        if (t.kind == TokenKind::EndOfFile) break;
        const std::size_t begin = std::min(t.location.offset, source.size());
        if (begin > previousEnd) {
            const std::string gap = source.substr(previousEnd, begin - previousEnd);
            // Preserve comments from trivia between tokens.
            for (std::size_t p = 0; p < gap.size();) {
                if (gap[p] == '/' && p + 1 < gap.size() && gap[p+1] == '/') {
                    indent(); out += gap.substr(p); newline(); break;
                }
                if (gap[p] == '/' && p + 1 < gap.size() && gap[p+1] == '*') {
                    auto e = gap.find("*/", p + 2); indent(); out += gap.substr(p, e == std::string::npos ? std::string::npos : e + 2 - p);
                    if (e == std::string::npos || gap.find('\n', p) != std::string::npos) newline(); else space();
                    p = e == std::string::npos ? gap.size() : e + 2; continue;
                }
                ++p;
            }
        }
        const auto k = t.kind;
        if (k == TokenKind::RightBrace) { if (!lineStart && !out.empty() && out.back() != '\n') newline(); if (depth) --depth; indent(); out += '}'; newline(); }
        else if (k == TokenKind::LeftBrace) { space(); indent(); out += '{'; ++depth; newline(); }
        else if (k == TokenKind::Semicolon) { indent(); out += ';'; if (parenDepth) space(); else newline(); }
        else if (k == TokenKind::Comma) { indent(); out += ','; space(); }
        else if (k == TokenKind::Dot) { indent(); out += '.'; }
        else if (k == TokenKind::Colon) { indent(); out += ':'; space(); }
        else if (k == TokenKind::LeftParen) { if (prev == TokenKind::KwIf || prev == TokenKind::KwWhile || prev == TokenKind::KwFor || prev == TokenKind::KwMatch) space(); indent(); out += '('; ++parenDepth; }
        else if (k == TokenKind::RightParen || k == TokenKind::RightBracket) { indent(); out += t.lexeme; if (k == TokenKind::RightParen && parenDepth) --parenDepth; }
        else if (k == TokenKind::LeftBracket) { indent(); out += '['; }
        else if (binary(k)) { space(); indent(); out += t.lexeme; space(); }
        else { if (word(k) && (word(prev) || prev == TokenKind::RightParen || prev == TokenKind::RightBracket)) space(); indent(); out += t.lexeme; }
        previousEnd = begin + t.lexeme.size(); prev = k;
    }
    if (previousEnd < source.size()) {
        const auto tail = source.substr(previousEnd);
        const auto lineComment = tail.find("//");
        const auto blockComment = tail.find("/*");
        const auto comment = std::min(lineComment == std::string::npos ? tail.size() : lineComment,
                                      blockComment == std::string::npos ? tail.size() : blockComment);
        if (comment < tail.size()) {
            if (!lineStart && !out.empty() && out.back() != '\n') newline();
            indent(); out += tail.substr(comment);
        }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
    out.push_back('\n');
    return out;
}
} // namespace orbit
