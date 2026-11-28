#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace orbit {
enum class TokenKind {
    EndOfFile, Identifier, Integer, Float, String,
    KwImport, KwFn, KwLet, KwVar, KwConst, KwReturn, KwIf, KwElse, KwWhile, KwLoop,
    KwFor, KwBreak, KwContinue, KwMatch, KwStruct, KwEnum, KwTrue, KwFalse, KwInt, KwFloat, KwBool, KwString, KwChar, KwVoid,
    LeftParen, RightParen, LeftBrace, RightBrace, LeftBracket, RightBracket, Comma, Dot, Colon, Semicolon,
    Arrow, FatArrow, Plus, Minus, Star, Slash, Percent, Equal, PlusEqual, MinusEqual, StarEqual, SlashEqual, EqualEqual, Bang, BangEqual,
    Less, LessEqual, Greater, GreaterEqual, AndAnd, OrOr
};

struct SourceLocation {
    std::size_t offset{0};
    std::size_t line{1};
    std::size_t column{1};
    std::string sourceFile;

    SourceLocation() = default;
    SourceLocation(std::size_t sourceOffset, std::size_t sourceLine,
                   std::size_t sourceColumn, std::string file = {})
        : offset(sourceOffset), line(sourceLine), column(sourceColumn),
          sourceFile(std::move(file)) {}
};

struct Token {
    TokenKind kind{TokenKind::EndOfFile};
    std::string lexeme;
    SourceLocation location;
};

std::string_view tokenKindName(TokenKind kind);
}
