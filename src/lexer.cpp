#include "orbit/lexer.hpp"
#include <cctype>
#include <unordered_map>

namespace orbit {
static const std::unordered_map<std::string, TokenKind> keywords = {
    {"import",TokenKind::KwImport},{"fn",TokenKind::KwFn},{"command",TokenKind::KwFn},{"let",TokenKind::KwLet},
    {"var",TokenKind::KwVar},{"const",TokenKind::KwConst},{"return",TokenKind::KwReturn},{"if",TokenKind::KwIf},
    {"else",TokenKind::KwElse},{"while",TokenKind::KwWhile},{"loop",TokenKind::KwLoop},{"for",TokenKind::KwFor},{"break",TokenKind::KwBreak},{"continue",TokenKind::KwContinue},{"match",TokenKind::KwMatch},{"struct",TokenKind::KwStruct},{"enum",TokenKind::KwEnum},
    {"true",TokenKind::KwTrue},{"false",TokenKind::KwFalse},{"int",TokenKind::KwInt},
    {"float",TokenKind::KwFloat},{"bool",TokenKind::KwBool},{"string",TokenKind::KwString},
    {"char",TokenKind::KwChar},{"void",TokenKind::KwVoid}
};
std::string_view tokenKindName(TokenKind k) {
#define K(x) case TokenKind::x: return #x
    switch(k) {
    K(EndOfFile); K(Identifier); K(Integer); K(Float); K(String);
    K(KwImport); K(KwFn); K(KwLet); K(KwVar); K(KwConst); K(KwReturn); K(KwIf); K(KwElse);
    K(KwWhile); K(KwLoop); K(KwFor); K(KwBreak); K(KwContinue); K(KwMatch); K(KwStruct); K(KwEnum); K(KwTrue); K(KwFalse); K(KwInt); K(KwFloat); K(KwBool);
    K(KwString); K(KwChar); K(KwVoid); K(LeftParen); K(RightParen); K(LeftBrace);
    K(RightBrace); K(LeftBracket); K(RightBracket); K(Comma); K(Dot); K(Colon); K(Semicolon); K(Arrow); K(FatArrow); K(Plus);
    K(Minus); K(Star); K(Slash); K(Percent); K(Equal); K(PlusEqual); K(MinusEqual); K(StarEqual); K(SlashEqual); K(EqualEqual); K(Bang);
    K(BangEqual); K(Less); K(LessEqual); K(Greater); K(GreaterEqual); K(AndAnd); K(OrOr);
    }
#undef K
    return "Unknown";
}
Lexer::Lexer(std::string source, DiagnosticEngine& d, std::string sourceFile)
    : source_(std::move(source)), diagnostics_(d), sourceFile_(std::move(sourceFile)) {
    diagnostics_.registerSource(sourceFile_, source_);
}
bool Lexer::isAtEnd() const { return current_ >= source_.size(); }
char Lexer::advance() { char c=source_[current_++]; if(c=='\n'){++line_;column_=1;}else ++column_; return c; }
bool Lexer::match(char e) { if(isAtEnd()||source_[current_]!=e)return false; advance();return true; }
char Lexer::peek() const { return isAtEnd()?'\0':source_[current_]; }
char Lexer::peekNext() const { return current_+1>=source_.size()?'\0':source_[current_+1]; }
void Lexer::add(TokenKind k) { tokens_.push_back({k,source_.substr(start_,current_-start_),{start_,startLine_,startColumn_,sourceFile_}}); }
void Lexer::skipWhitespaceAndComments() {
    for (;;) {
        char c=peek();
        if(c==' '||c=='\r'||c=='\t'||c=='\n'){advance();continue;}
        if(c=='/'&&peekNext()=='/') { while(peek()!='\n'&&!isAtEnd())advance(); continue; }
        if(c=='/'&&peekNext()=='*') {
            auto loc=SourceLocation{current_,line_,column_,sourceFile_}; advance();advance();
            while(!(peek()=='*'&&peekNext()=='/')&&!isAtEnd())advance();
            if(isAtEnd()) diagnostics_.report(loc,"unterminated block comment");
            else {advance();advance();}
            continue;
        }
        break;
    }
}
void Lexer::identifier() {
    while(std::isalnum(static_cast<unsigned char>(peek()))||peek()=='_')advance();
    auto text=source_.substr(start_,current_-start_);
    auto it=keywords.find(text); add(it==keywords.end()?TokenKind::Identifier:it->second);
}
void Lexer::number() {
    while(std::isdigit(static_cast<unsigned char>(peek())))advance();
    bool isFloat=false;
    if(peek()=='.'&&std::isdigit(static_cast<unsigned char>(peekNext()))) {
        isFloat=true; advance(); while(std::isdigit(static_cast<unsigned char>(peek())))advance();
    }
    add(isFloat?TokenKind::Float:TokenKind::Integer);
}
void Lexer::string() {
    while (!isAtEnd() && peek() != '"') {
        if (peek() == '\n') break;
        if (peek() == '\\') {
            advance();
            if (!isAtEnd()) advance();
        } else {
            advance();
        }
    }
    if (peek() != '"') diagnostics_.report({start_,startLine_,startColumn_,sourceFile_},"unterminated string literal");
    else { advance(); add(TokenKind::String); }
}
void Lexer::scanToken() {
    char c=advance();
    switch(c) {
    case '(':add(TokenKind::LeftParen);break; case ')':add(TokenKind::RightParen);break;
    case '{':add(TokenKind::LeftBrace);break; case '}':add(TokenKind::RightBrace);break;
    case '[':add(TokenKind::LeftBracket);break; case ']':add(TokenKind::RightBracket);break;
    case ',':add(TokenKind::Comma);break; case '.':add(TokenKind::Dot);break;
    case ':':add(TokenKind::Colon);break; case ';':add(TokenKind::Semicolon);break;
    case '+':add(match('=')?TokenKind::PlusEqual:TokenKind::Plus);break; case '-':if(match('>'))add(TokenKind::Arrow);else add(match('=')?TokenKind::MinusEqual:TokenKind::Minus);break;
    case '*':add(match('=')?TokenKind::StarEqual:TokenKind::Star);break; case '/':add(match('=')?TokenKind::SlashEqual:TokenKind::Slash);break; case '%':add(TokenKind::Percent);break;
    case '=':if(match('='))add(TokenKind::EqualEqual);else if(match('>'))add(TokenKind::FatArrow);else add(TokenKind::Equal);break;
    case '!':add(match('=')?TokenKind::BangEqual:TokenKind::Bang);break;
    case '<':add(match('=')?TokenKind::LessEqual:TokenKind::Less);break;
    case '>':add(match('=')?TokenKind::GreaterEqual:TokenKind::Greater);break;
    case '&':if(match('&'))add(TokenKind::AndAnd);else diagnostics_.report({start_,startLine_,startColumn_,sourceFile_},"unexpected '&'; did you mean '&&'?");break;
    case '|':if(match('|'))add(TokenKind::OrOr);else diagnostics_.report({start_,startLine_,startColumn_,sourceFile_},"unexpected '|'; did you mean '||'?");break;
    case '"':string();break;
    default:
        if(std::isdigit(static_cast<unsigned char>(c)))number();
        else if(std::isalpha(static_cast<unsigned char>(c))||c=='_')identifier();
        else diagnostics_.report({start_,startLine_,startColumn_,sourceFile_},"unexpected character");
    }
}
std::vector<Token> Lexer::scanTokens() {
    if (scanned_) return tokens_;
    scanned_ = true;
    while(!isAtEnd()) { skipWhitespaceAndComments(); if(isAtEnd())break; start_=current_;startLine_=line_;startColumn_=column_;scanToken(); }
    tokens_.push_back({TokenKind::EndOfFile,"",{current_,line_,column_,sourceFile_}});
    return tokens_;
}
}
