#include "orbit/runtime.hpp"
#include "orbit/olje.hpp"
#include "og/og.hpp"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cctype>
#include <random>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>
#include <unordered_set>
#include <limits>
#include <new>
#include <stdexcept>
#include <functional>
#include <optional>
#include <thread>
#include <fstream>
#include <filesystem>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace orbit {
namespace {
// UTF-8 helpers: malformed byte sequences are treated as individual bytes so
// string operations remain deterministic and never read beyond the input.
std::size_t utf8SequenceLength(const std::string& text, std::size_t pos) {
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    if (pos >= text.size()) return 0;
    const unsigned char lead = byte(pos);
    if (lead <= 0x7F) return 1;
    const auto continuation = [&](std::size_t i) { return i < text.size() && (byte(i) & 0xC0) == 0x80; };
    if (lead >= 0xC2 && lead <= 0xDF && continuation(pos + 1)) return 2;
    if (lead == 0xE0 && pos + 2 < text.size() && byte(pos + 1) >= 0xA0 && byte(pos + 1) <= 0xBF && continuation(pos + 2)) return 3;
    if (((lead >= 0xE1 && lead <= 0xEC) || (lead >= 0xEE && lead <= 0xEF)) && continuation(pos + 1) && continuation(pos + 2)) return 3;
    if (lead == 0xED && pos + 2 < text.size() && byte(pos + 1) >= 0x80 && byte(pos + 1) <= 0x9F && continuation(pos + 2)) return 3;
    if (lead == 0xF0 && pos + 3 < text.size() && byte(pos + 1) >= 0x90 && byte(pos + 1) <= 0xBF && continuation(pos + 2) && continuation(pos + 3)) return 4;
    if (lead >= 0xF1 && lead <= 0xF3 && continuation(pos + 1) && continuation(pos + 2) && continuation(pos + 3)) return 4;
    if (lead == 0xF4 && pos + 3 < text.size() && byte(pos + 1) >= 0x80 && byte(pos + 1) <= 0x8F && continuation(pos + 2) && continuation(pos + 3)) return 4;
    return 1;
}
std::vector<std::size_t> utf8Offsets(const std::string& text) {
    std::vector<std::size_t> offsets;
    offsets.reserve(text.size() + 1);
    for (std::size_t pos = 0; pos < text.size();) {
        offsets.push_back(pos);
        pos += utf8SequenceLength(text, pos);
    }
    offsets.push_back(text.size());
    return offsets;
}
std::string utf8Reverse(const std::string& text) {
    const auto offsets = utf8Offsets(text);
    std::string result;
    result.reserve(text.size());
    for (std::size_t i = offsets.size() - 1; i > 0; --i)
        result.append(text, offsets[i - 1], offsets[i] - offsets[i - 1]);
    return result;
}

std::uint32_t utf8CodePointAt(const std::string& text, std::size_t pos, std::size_t length) {
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    if (length == 1) return byte(pos);
    std::uint32_t cp = length == 2 ? (byte(pos) & 0x1Fu) : length == 3 ? (byte(pos) & 0x0Fu) : (byte(pos) & 0x07u);
    for (std::size_t i = 1; i < length; ++i) cp = (cp << 6) | (byte(pos + i) & 0x3Fu);
    return cp;
}
void appendUtf8(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7Fu) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}
bool unicodeWhitespace(std::uint32_t cp) {
    return cp == 0x09u || cp == 0x0Au || cp == 0x0Bu || cp == 0x0Cu || cp == 0x0Du ||
           cp == 0x20u || cp == 0x85u || cp == 0xA0u || cp == 0x1680u ||
           (cp >= 0x2000u && cp <= 0x200Au) || cp == 0x2028u || cp == 0x2029u ||
           cp == 0x202Fu || cp == 0x205Fu || cp == 0x3000u;
}
bool unicodeDigit(std::uint32_t cp) {
    return (cp >= '0' && cp <= '9') || (cp >= 0x0660u && cp <= 0x0669u) ||
           (cp >= 0x06F0u && cp <= 0x06F9u) || (cp >= 0x0966u && cp <= 0x096Fu);
}
bool unicodeLetter(std::uint32_t cp) {
    return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
           (cp >= 0x00C0u && cp <= 0x00D6u) || (cp >= 0x00D8u && cp <= 0x00F6u) ||
           (cp >= 0x00F8u && cp <= 0x02AFu) ||
           (cp >= 0x0370u && cp <= 0x052Fu) ||
           (cp >= 0x1E00u && cp <= 0x1EFFu);
}
std::uint32_t unicodeCaseMap(std::uint32_t cp, bool upper) {
    if (upper) {
        if (cp >= 'a' && cp <= 'z') return cp - 0x20u;
        if ((cp >= 0x00E0u && cp <= 0x00F6u) || (cp >= 0x00F8u && cp <= 0x00FEu)) return cp - 0x20u;
        if (cp >= 0x0430u && cp <= 0x044Fu) return cp - 0x20u;
        if (cp == 0x0451u) return 0x0401u;
        if (cp >= 0x0450u && cp <= 0x045Fu) return cp - 0x50u;
        if ((cp >= 0x03B1u && cp <= 0x03C1u) || (cp >= 0x03C3u && cp <= 0x03CBu)) return cp - 0x20u;
    } else {
        if (cp >= 'A' && cp <= 'Z') return cp + 0x20u;
        if ((cp >= 0x00C0u && cp <= 0x00D6u) || (cp >= 0x00D8u && cp <= 0x00DEu)) return cp + 0x20u;
        if (cp >= 0x0410u && cp <= 0x042Fu) return cp + 0x20u;
        if (cp == 0x0401u) return 0x0451u;
        if (cp >= 0x0400u && cp <= 0x040Fu) return cp + 0x50u;
        if ((cp >= 0x0391u && cp <= 0x03A1u) || (cp >= 0x03A3u && cp <= 0x03ABu)) return cp + 0x20u;
    }
    return cp;
}
std::string unicodeCase(const std::string& text, bool upper) {
    std::string result;
    result.reserve(text.size());
    for (std::size_t pos = 0; pos < text.size();) {
        const auto length = utf8SequenceLength(text, pos);
        const auto cp = utf8CodePointAt(text, pos, length);
        if (length == 1 && static_cast<unsigned char>(text[pos]) >= 0x80u) result.push_back(text[pos]);
        else appendUtf8(result, unicodeCaseMap(cp, upper));
        pos += length;
    }
    return result;
}
std::string trimUtf8(const std::string& text, bool trimLeading, bool trimTrailing) {
    const auto offsets = utf8Offsets(text);
    std::size_t first = 0, last = offsets.size() - 1;
    if (trimLeading) {
        while (first < last) {
            const auto pos = offsets[first];
            if (!unicodeWhitespace(utf8CodePointAt(text, pos, offsets[first + 1] - pos))) break;
            ++first;
        }
    }
    if (trimTrailing) {
        while (last > first) {
            const auto pos = offsets[last - 1];
            if (!unicodeWhitespace(utf8CodePointAt(text, pos, offsets[last] - pos))) break;
            --last;
        }
    }
    return text.substr(offsets[first], offsets[last] - offsets[first]);
}
template <typename Predicate>
bool allUtf8CodePoints(const std::string& text, Predicate predicate) {
    if (text.empty()) return false;
    for (std::size_t pos = 0; pos < text.size();) {
        const auto length = utf8SequenceLength(text, pos);
        if (length == 1 && static_cast<unsigned char>(text[pos]) >= 0x80u) return false;
        if (!predicate(utf8CodePointAt(text, pos, length))) return false;
        pos += length;
    }
    return true;
}
std::string jsonEscape(const std::string& value) {
    std::string out; out.reserve(value.size()+8);
    for (unsigned char c : value) {
        switch (c) { case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break; case '\f': out += "\\f"; break; case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
        default: if (c < 0x20) { const char* hex="0123456789abcdef"; out += "\\u00"; out += hex[c>>4]; out += hex[c&15]; } else out += static_cast<char>(c); }
    }
    return out;
}
bool referencesContainer(const RuntimeValue& value, const void* target,
                         std::unordered_set<const ArrayObject*>& seenArrays,
                         std::unordered_set<const StructObject*>& seenStructs) {
    if (const auto* array = std::get_if<std::shared_ptr<ArrayObject>>(&value)) {
        if (!*array) return false;
        if (array->get() == target) return true;
        if (!seenArrays.insert(array->get()).second) return false;
        for (const auto& item : (*array)->values)
            if (referencesContainer(item, target, seenArrays, seenStructs)) return true;
    } else if (const auto* object = std::get_if<std::shared_ptr<StructObject>>(&value)) {
        if (!*object) return false;
        if (object->get() == target) return true;
        if (!seenStructs.insert(object->get()).second) return false;
        for (const auto& [_, item] : (*object)->fields)
            if (referencesContainer(item, target, seenArrays, seenStructs)) return true;
    }
    return false;
}

bool wouldCreateContainerCycle(const RuntimeValue& value, const void* target) {
    std::unordered_set<const ArrayObject*> seenArrays;
    std::unordered_set<const StructObject*> seenStructs;
    return referencesContainer(value, target, seenArrays, seenStructs);
}

std::optional<std::int64_t> exactInt64(const RuntimeValue& value) {
    if (const auto* integer = std::get_if<std::int64_t>(&value)) return *integer;
    const auto* number = std::get_if<double>(&value);
    if (!number || !std::isfinite(*number) || std::trunc(*number) != *number ||
        *number < -9223372036854775808.0 || *number >= 9223372036854775808.0)
        return std::nullopt;
    return static_cast<std::int64_t>(*number);
}

std::optional<int> exactInt32(const RuntimeValue& value) {
    const auto integer = exactInt64(value);
    if (!integer || *integer < std::numeric_limits<int>::min() ||
        *integer > std::numeric_limits<int>::max()) return std::nullopt;
    return static_cast<int>(*integer);
}

std::string jsonStringForKey(const std::string& json, const std::string& key) {
    const std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle); if (pos == std::string::npos) return {};
    pos = json.find(':', pos + needle.size()); if (pos == std::string::npos) return {};
    pos = json.find('"', pos + 1); if (pos == std::string::npos) return {};
    std::string out;
    for (++pos; pos < json.size(); ++pos) {
        char c=json[pos]; if(c=='"') return out;
        if(c=='\\' && pos+1<json.size()) { char n=json[++pos]; switch(n) {
            case 'n': out+='\n'; break; case 'r': out+='\r'; break; case 't': out+='\t'; break;
            case 'b': out+='\b'; break; case 'f': out+='\f'; break; case '"': out+='"'; break; case '\\': out+='\\'; break;
            case '/': out+='/'; break; default: out+=n; break; } }
        else out+=c;
    }
    return {};
}
#ifdef _WIN32
std::wstring widenUtf8(const std::string& text) {
    if (text.empty()) return {};
    int count=MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0);
    if(count<=0) return {};
    std::wstring out(static_cast<std::size_t>(count),L'\0');
    MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),out.data(),count); return out;
}
std::string localHttpRequest(const std::string& url,const std::string& method,const std::string& body,std::string& error) {
    URL_COMPONENTS parts{}; parts.dwStructSize=sizeof(parts); parts.dwSchemeLength=static_cast<DWORD>(-1);
    parts.dwHostNameLength=static_cast<DWORD>(-1); parts.dwUrlPathLength=static_cast<DWORD>(-1); parts.dwExtraInfoLength=static_cast<DWORD>(-1);
    auto wideUrl=widenUtf8(url);
    if(wideUrl.empty() || !WinHttpCrackUrl(wideUrl.c_str(),static_cast<DWORD>(wideUrl.size()),0,&parts)) { error="invalid URL"; return {}; }
    if(parts.nScheme!=INTERNET_SCHEME_HTTP) { error="only local HTTP endpoints are supported by this build"; return {}; }
    std::wstring hostCheck(parts.lpszHostName,parts.dwHostNameLength);
    if(hostCheck!=L"localhost" && hostCheck!=L"127.0.0.1" && hostCheck!=L"::1") { error="network access is restricted to localhost"; return {}; }
    std::wstring host(parts.lpszHostName,parts.dwHostNameLength), path(parts.lpszUrlPath,parts.dwUrlPathLength);
    if(parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
    HINTERNET session=WinHttpOpen(L"ORBIT-LANG/0.7.14",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session){error="WinHTTP session could not be opened";return {};}
    WinHttpSetTimeouts(session,3000,3000,5000,60000);
    HINTERNET connection=WinHttpConnect(session,host.c_str(),parts.nPort,0);
    if(!connection){WinHttpCloseHandle(session);error="cannot connect to local AI server";return {};}
    auto wideMethod=widenUtf8(method);
    HINTERNET request=WinHttpOpenRequest(connection,wideMethod.c_str(),path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0);
    if(!request){WinHttpCloseHandle(connection);WinHttpCloseHandle(session);error="cannot create HTTP request";return {};}
    const wchar_t* headers=L"Content-Type: application/json; charset=utf-8\r\nAccept: application/json\r\n";
    BOOL sent=WinHttpSendRequest(request,headers,static_cast<DWORD>(-1),body.empty()?WINHTTP_NO_REQUEST_DATA:(LPVOID)body.data(),static_cast<DWORD>(body.size()),static_cast<DWORD>(body.size()),0);
    if(!sent || !WinHttpReceiveResponse(request,nullptr)){error="HTTP request failed; check that LM Studio server is running";}
    std::string response;
    if(error.empty()) { DWORD available=0; do { available=0; if(!WinHttpQueryDataAvailable(request,&available)) break; if(!available) break;
        std::string chunk(available,'\0'); DWORD read=0; if(!WinHttpReadData(request,chunk.data(),available,&read)) break; chunk.resize(read); response+=chunk;
        if(response.size()>8*1024*1024){error="HTTP response exceeds 8 MiB limit";response.clear();break;}
    } while(available>0); }
    WinHttpCloseHandle(request);WinHttpCloseHandle(connection);WinHttpCloseHandle(session);return response;
}
#endif
}
Interpreter::Interpreter(const std::vector<Token>& t, DiagnosticEngine& d, std::ostream& out, std::istream& in)
    : tokens_(t), diagnostics_(d), output_(out), input_(in) { scopes_.emplace_back(); indexTypes(); indexFunctions(); }
Interpreter::Interpreter(const std::vector<Token>& t, DiagnosticEngine& d, std::ostream& out)
    : Interpreter(t, d, out, std::cin) {}
const Token& Interpreter::peek(std::size_t n) const { auto i=current_+n; return tokens_[i<tokens_.size()?i:tokens_.size()-1]; }
bool Interpreter::atEnd() const { return peek().kind==TokenKind::EndOfFile; }
bool Interpreter::check(TokenKind k) const { return !atEnd()&&peek().kind==k; }
bool Interpreter::match(TokenKind k) { if(!check(k))return false;advance();return true; }
const Token& Interpreter::advance() { if(!atEnd())++current_;return tokens_[current_-1]; }
bool Interpreter::consume(TokenKind k,const std::string& m) { if(check(k)){advance();return true;}runtimeError(peek(),m);return false; }
void Interpreter::skipImports(){while(match(TokenKind::KwImport)){while(!atEnd()&&!match(TokenKind::Semicolon))advance();}}
void Interpreter::indexTypes() {
    for (std::size_t i = 0; i + 2 < tokens_.size(); ++i) {
        if ((tokens_[i].kind != TokenKind::KwStruct && tokens_[i].kind != TokenKind::KwEnum) || tokens_[i+1].kind != TokenKind::Identifier || tokens_[i+2].kind != TokenKind::LeftBrace) continue;
        const auto typeName = tokens_[i+1].lexeme; std::size_t j=i+3;
        if (tokens_[i].kind == TokenKind::KwStruct) {
            StructType type;
            while (j < tokens_.size() && tokens_[j].kind != TokenKind::RightBrace) {
                if (tokens_[j].kind == TokenKind::Identifier) {
                    TypeField field; field.name=tokens_[j].lexeme; field.location=tokens_[j].location; ++j;
                    if (j<tokens_.size() && tokens_[j].kind==TokenKind::Colon) ++j;
                    if (j<tokens_.size()) field.type=tokens_[j++].lexeme;
                    type.fields.push_back(std::move(field));
                } else ++j;
            }
            structTypes_[typeName]=std::move(type);
        } else {
            std::vector<std::string> variants;
            while (j<tokens_.size() && tokens_[j].kind!=TokenKind::RightBrace) { if(tokens_[j].kind==TokenKind::Identifier) variants.push_back(tokens_[j].lexeme); ++j; }
            enumTypes_[typeName]=std::move(variants);
        }
    }
}
void Interpreter::indexFunctions(){
    for(std::size_t i=0;i+1<tokens_.size();++i){
        if(tokens_[i].kind!=TokenKind::KwFn||tokens_[i+1].kind!=TokenKind::Identifier)continue;
        Function fn; fn.name=tokens_[i+1].lexeme; fn.declarationToken=tokens_[i+1];
        std::size_t j=i+2;
        if(j>=tokens_.size()||tokens_[j].kind!=TokenKind::LeftParen)continue;
        ++j;
        while(j<tokens_.size()&&tokens_[j].kind!=TokenKind::RightParen&&tokens_[j].kind!=TokenKind::EndOfFile){
            if(tokens_[j].kind==TokenKind::Identifier){Parameter p; p.name=tokens_[j].lexeme;p.location=tokens_[j].location;++j;
                if(j<tokens_.size()&&tokens_[j].kind==TokenKind::Colon)++j;
                if(j<tokens_.size()){p.type=tokens_[j].lexeme;++j;} fn.parameters.push_back(std::move(p));
            } else ++j;
            if(j<tokens_.size()&&tokens_[j].kind==TokenKind::Comma)++j;
        }
        if(j<tokens_.size()&&tokens_[j].kind==TokenKind::RightParen)++j;
        if(j<tokens_.size()&&tokens_[j].kind==TokenKind::Arrow){++j;if(j<tokens_.size()){fn.returnType=tokens_[j].lexeme;++j;}}
        while(j<tokens_.size()&&tokens_[j].kind!=TokenKind::LeftBrace&&tokens_[j].kind!=TokenKind::EndOfFile)++j;
        if(j>=tokens_.size()||tokens_[j].kind!=TokenKind::LeftBrace)continue;
        fn.bodyBegin=j+1;int depth=1;++j;
        while(j<tokens_.size()&&depth){if(tokens_[j].kind==TokenKind::LeftBrace)++depth;else if(tokens_[j].kind==TokenKind::RightBrace)--depth;if(depth)++j;}
        fn.bodyEnd=j;functions_[fn.name]=std::move(fn);
    }
}
bool Interpreter::enterMain(){
    auto it=functions_.find("main");
    if(it==functions_.end()){runtimeError(peek(),"no 'main' function found");return false;}
    if(!it->second.parameters.empty()){runtimeError(it->second.declarationToken,"main() cannot have parameters in this runtime");return false;}
    current_=it->second.bodyBegin;return true;
}
RuntimeValue Interpreter::callFunction(const Function& fn,const std::vector<RuntimeValue>& args,const Token& callToken){
    if(args.size()!=fn.parameters.size()){runtimeError(callToken,"function '"+fn.name+"' expects "+std::to_string(fn.parameters.size())+" argument(s), got "+std::to_string(args.size()));return std::int64_t{0};}
    for(std::size_t i=0;i<args.size();++i){
        const auto& type=fn.parameters[i].type; const auto& value=args[i];
        if(!valueMatchesType(type,value)) runtimeError(callToken,"argument '"+fn.parameters[i].name+"' of function '"+fn.name+"' expects "+type+" but received "+valueToString(value));
    }
    if(diagnostics_.hasErrors())return std::int64_t{0};
    if(callDepth_>=256){runtimeError(callToken,"maximum function call depth (256) exceeded");return std::int64_t{0};}
    ++functionCalls_;
    auto savedCurrent=current_;auto savedReturned=returned_;auto savedReturnHasValue=returnHasValue_;auto savedReturnValue=returnValue_;auto savedBreak=break_;auto savedContinue=continue_;auto savedLoopDepth=loopDepth_;
    ++callDepth_;
    maxCallDepth_ = std::max(maxCallDepth_, callDepth_);
    returned_=false;returnHasValue_=false;returnValue_=std::int64_t{0};break_=false;continue_=false;loopDepth_=0;
    scopes_.emplace_back();
    for(std::size_t i=0;i<args.size();++i)scopes_.back().emplace(fn.parameters[i].name,Variable{args[i],false,fn.parameters[i].location});
    current_=fn.bodyBegin;executeBlock(false);
    RuntimeValue result=returnValue_;
    if(fn.returnType!="void"&&(!returned_||!returnHasValue_)&&!diagnostics_.hasErrors())runtimeError(callToken,"function '"+fn.name+"' must return a value of type "+fn.returnType);
    if(fn.returnType=="void"&&returnHasValue_)runtimeError(callToken,"void function '"+fn.name+"' cannot return a value");
    if(returnHasValue_){
        if(fn.returnType!="void"&&!valueMatchesType(fn.returnType,result))
            runtimeError(callToken,"function '"+fn.name+"' returned a value incompatible with type "+fn.returnType);
    }
    scopes_.pop_back();current_=savedCurrent;returned_=savedReturned;returnHasValue_=savedReturnHasValue;returnValue_=savedReturnValue;break_=savedBreak;continue_=savedContinue;loopDepth_=savedLoopDepth;--callDepth_;
    return result;
}
bool Interpreter::run(){
    runStarted_ = std::chrono::steady_clock::now();
    if(!enterMain()) return false;
    auto it=functions_.find("main");
    (void)callFunction(it->second,{},it->second.declarationToken);
    graphics_.shutdown();
    og::shutdown();
    return !diagnostics_.hasErrors();
}
void Interpreter::executeBlock(bool createScope){
    if(createScope)scopes_.emplace_back();
    // break/continue must unwind nested blocks without leaving their closing braces
    // behind. Skip the rest of each active block, then let the loop consume the flag.
    while(!atEnd()&&!check(TokenKind::RightBrace)&&!diagnostics_.hasErrors()){
        auto before=current_;
        if(returned_||break_||continue_) skipStatement();
        else executeStatement();
        if(current_==before&&!atEnd())advance();
    }
    if (check(TokenKind::RightBrace)) {
        advance();
    } else if (!atEnd()) {
        if (diagnostics_.hasErrors()) {
            // An earlier runtime error may have stopped statement execution in the
            // middle of this block. Consume its remainder without producing a
            // misleading secondary "expected '}'" diagnostic.
            int depth = 0;
            while (!atEnd()) {
                if (check(TokenKind::LeftBrace)) { ++depth; advance(); }
                else if (check(TokenKind::RightBrace)) {
                    advance();
                    if (depth == 0) break;
                    --depth;
                } else advance();
            }
        } else {
            runtimeError(peek(), "expected '}' after block");
        }
    }
    if(createScope&&scopes_.size()>1)scopes_.pop_back();
}
void Interpreter::skipStatement(){
    if(match(TokenKind::LeftBrace)){int depth=1;while(!atEnd()&&depth){if(match(TokenKind::LeftBrace))++depth;else if(match(TokenKind::RightBrace))--depth;else advance();}return;}
    if (match(TokenKind::KwMatch)) {
        if (match(TokenKind::LeftParen)) {
            int depth = 1;
            while (!atEnd() && depth) {
                if (match(TokenKind::LeftParen)) ++depth;
                else if (match(TokenKind::RightParen)) --depth;
                else advance();
            }
        }
        while (!atEnd() && !check(TokenKind::LeftBrace)) advance();
        if (check(TokenKind::LeftBrace)) skipStatement();
        return;
    }
    if(check(TokenKind::KwIf)||check(TokenKind::KwWhile)||check(TokenKind::KwLoop)){
        const bool isIf=check(TokenKind::KwIf); const bool isLoop=check(TokenKind::KwLoop); advance();
        if(!isLoop && match(TokenKind::LeftParen)){int depth=1;while(!atEnd()&&depth){if(match(TokenKind::LeftParen))++depth;else if(match(TokenKind::RightParen))--depth;else advance();}}
        skipStatement();
        if(isIf&&match(TokenKind::KwElse))skipStatement();
        return;
    }
    if(match(TokenKind::KwFor)){
        if(match(TokenKind::LeftParen)){int depth=1;while(!atEnd()&&depth){if(match(TokenKind::LeftParen))++depth;else if(match(TokenKind::RightParen))--depth;else advance();}}
        skipStatement();return;
    }
    int parens=0;while(!atEnd()){
        if(check(TokenKind::LeftParen)){++parens;advance();continue;}
        if(check(TokenKind::RightParen)){if(parens>0)--parens;advance();continue;}
        if(parens==0&&check(TokenKind::Semicolon)){advance();return;}
        if(parens==0&&check(TokenKind::RightBrace))return;
        advance();
    }
}
void Interpreter::executeStatement(){
    ++statementsExecuted_;
    if(match(TokenKind::LeftBrace)){executeBlock();return;}
    if(check(TokenKind::KwLet)||check(TokenKind::KwVar)||check(TokenKind::KwConst)){executeVariable();return;}
    if(check(TokenKind::KwReturn)){executeReturn();return;}
    if(check(TokenKind::KwIf)){executeIf();return;}
    if(check(TokenKind::KwWhile)){executeWhile();return;}
    if(check(TokenKind::KwLoop)){executeLoop();return;}
    if(check(TokenKind::KwFor)){executeFor();return;}
    if(check(TokenKind::KwMatch)){executeMatch();return;}
    if(check(TokenKind::KwBreak)){executeBreakContinue(true);return;}
    if(check(TokenKind::KwContinue)){executeBreakContinue(false);return;}
    if(check(TokenKind::Identifier)&&peek(1).kind==TokenKind::LeftParen&&peek().lexeme=="print"){executePrint();return;}
    if (check(TokenKind::Identifier)) {
        std::size_t offset = 1;
        while (peek(offset).kind == TokenKind::Dot && peek(offset + 1).kind == TokenKind::Identifier) offset += 2;
        if (peek(offset).kind == TokenKind::LeftParen) {
            (void)expression();
            consume(TokenKind::Semicolon, "expected ';' after function call");
            return;
        }
    }
    if (check(TokenKind::Identifier)) {
        std::size_t offset=1;
        bool selecting=true;
        while(selecting) {
            if(peek(offset).kind==TokenKind::Dot && peek(offset+1).kind==TokenKind::Identifier) offset+=2;
            else if(peek(offset).kind==TokenKind::LeftBracket) { int depth=1; ++offset; while(depth>0 && peek(offset).kind!=TokenKind::EndOfFile) { if(peek(offset).kind==TokenKind::LeftBracket)++depth; else if(peek(offset).kind==TokenKind::RightBracket)--depth; ++offset; } }
            else selecting=false;
        }
        auto k=peek(offset).kind;
        if(k==TokenKind::Equal||k==TokenKind::PlusEqual||k==TokenKind::MinusEqual||k==TokenKind::StarEqual||k==TokenKind::SlashEqual){executeAssignment();return;}
    }
    if(match(TokenKind::Semicolon))return;
    runtimeError(peek(),"unsupported statement in ORBIT 0.7.14 runtime");synchronize();
}
void Interpreter::executeVariable(){
    auto keyword=advance();bool mut=keyword.kind==TokenKind::KwVar;
    if(!check(TokenKind::Identifier)){runtimeError(peek(),"expected variable name");synchronize();return;}
    auto name=advance();if(match(TokenKind::Colon)){if(!atEnd())advance();}
    if(!consume(TokenKind::Equal,"expected '=' and an initializer")){synchronize();return;}
    auto value=expression();if(!consume(TokenKind::Semicolon,"expected ';' after variable declaration")){synchronize();return;}
    auto& scope=scopes_.back();if(scope.contains(name.lexeme)){runtimeError(name,"variable '"+name.lexeme+"' is already declared in this scope");return;}
    scope.emplace(name.lexeme,Variable{std::move(value),mut,name.location});
}
void Interpreter::executePrint(){advance();advance();bool first=true;if(!check(TokenKind::RightParen)){do{auto v=expression();if(!first)output_<<' ';output_<<valueToString(v);first=false;}while(match(TokenKind::Comma));}consume(TokenKind::RightParen,"expected ')' after print arguments");consume(TokenKind::Semicolon,"expected ';' after print");output_<<'\n';}
void Interpreter::executeAssignment() {
    const Token root=advance(); auto* var=resolve(root.lexeme);
    if(!var){runtimeError(root,"assignment to unknown variable '"+root.lexeme+"'");synchronize();return;}
    RuntimeValue* target=&var->value;
    std::string ownerType, ownerField;
    std::vector<const void*> containerAncestors;
    while(check(TokenKind::Dot)||check(TokenKind::LeftBracket)) {
        if(match(TokenKind::Dot)) {
            Token field=advance();
            if(!std::holds_alternative<std::shared_ptr<StructObject>>(*target)){runtimeError(field,"field access requires a structure");return;}
            auto obj=std::get<std::shared_ptr<StructObject>>(*target);
            containerAncestors.push_back(obj.get());
            auto it=obj->fields.find(field.lexeme);
            if(it==obj->fields.end()){runtimeError(field,"unknown structure field '"+field.lexeme+"'");return;}
            ownerType=obj->type; ownerField=field.lexeme; target=&it->second;
        } else {
            advance(); auto idxv=expression(); consume(TokenKind::RightBracket,"expected ']' after array index");
            if(!std::holds_alternative<std::shared_ptr<ArrayObject>>(*target)||!isNumeric(idxv)){runtimeError(root,"array index requires an array and numeric index");return;}
            auto a=std::get<std::shared_ptr<ArrayObject>>(*target);
            containerAncestors.push_back(a.get());
            const auto parsedIndex = exactInt64(idxv);
            if (!parsedIndex) { runtimeError(root, "array index must be a finite integer"); return; }
            auto idx=*parsedIndex;
            if(idx<0||static_cast<std::size_t>(idx)>=a->values.size()){runtimeError(root,"array index out of bounds");return;}
            ownerType.clear(); ownerField.clear(); target=&a->values[static_cast<std::size_t>(idx)];
        }
    }
    Token op=advance(); auto value=expression(); consume(TokenKind::Semicolon,"expected ';' after assignment");
    if(target==&var->value&&!var->mutableValue){runtimeError(root,"cannot assign to immutable variable '"+root.lexeme+"'");return;}
    for (const void* ancestor : containerAncestors) {
        if (wouldCreateContainerCycle(value, ancestor)) {
            runtimeError(root, "container assignment would create a reference cycle");
            return;
        }
    }
    if(!ownerType.empty()) {
        const auto typeIt=structTypes_.find(ownerType);
        if(typeIt!=structTypes_.end()) {
            const auto fieldIt=std::find_if(typeIt->second.fields.begin(),typeIt->second.fields.end(),[&](const TypeField& f){return f.name==ownerField;});
            if(fieldIt!=typeIt->second.fields.end()&&!valueMatchesType(fieldIt->type,value)) { runtimeError(root,"type mismatch assigning structure field '"+ownerField+"': expected "+fieldIt->type); return; }
        }
    }
    if(op.kind!=TokenKind::Equal){Token base=op;base.kind=op.kind==TokenKind::PlusEqual?TokenKind::Plus:op.kind==TokenKind::MinusEqual?TokenKind::Minus:op.kind==TokenKind::StarEqual?TokenKind::Star:TokenKind::Slash;value=applyBinary(base,*target,std::move(value));}
    *target=std::move(value);
}
void Interpreter::executeReturn(){advance();returnHasValue_=!check(TokenKind::Semicolon);if(returnHasValue_)returnValue_=expression();consume(TokenKind::Semicolon,"expected ';' after return");returned_=true;}
std::size_t Interpreter::statementEnd(std::size_t start) const {
    if(start>=tokens_.size())return start;
    if(tokens_[start].kind==TokenKind::LeftBrace){int d=1;for(std::size_t i=start+1;i<tokens_.size();++i){if(tokens_[i].kind==TokenKind::LeftBrace)++d;else if(tokens_[i].kind==TokenKind::RightBrace&&--d==0)return i+1;}return tokens_.size()-1;}
    int par=0,br=0;for(std::size_t i=start;i<tokens_.size();++i){auto k=tokens_[i].kind;if(k==TokenKind::LeftParen)++par;else if(k==TokenKind::RightParen)--par;else if(k==TokenKind::LeftBrace)++br;else if(k==TokenKind::RightBrace){if(br==0)return i;--br;}else if(k==TokenKind::Semicolon&&par==0&&br==0)return i+1;}return tokens_.size()-1;
}
RuntimeValue Interpreter::evaluateRange(std::size_t begin,std::size_t end){auto save=current_;current_=begin;auto v=expression();if(current_!=end&& !diagnostics_.hasErrors())runtimeError(peek(),"invalid condition expression");current_=save;return v;}
void Interpreter::executeIf(){
    advance();bool par=match(TokenKind::LeftParen);auto cb=current_;std::size_t ce=cb;
    if(par){int depth=1;while(ce<tokens_.size()&&depth){if(tokens_[ce].kind==TokenKind::LeftParen)++depth;else if(tokens_[ce].kind==TokenKind::RightParen)--depth;if(depth)++ce;}}
    else {while(ce<tokens_.size()&&tokens_[ce].kind!=TokenKind::LeftBrace)++ce;}
    auto condition=evaluateRange(cb,ce);current_=par?ce+1:ce;bool take=truthy(condition);
    if(take)executeStatement();else skipStatement();
    if(match(TokenKind::KwElse)){if(take)skipStatement();else executeStatement();}
}
void Interpreter::executeWhile(){
    advance();if(!consume(TokenKind::LeftParen,"expected '(' after while")){synchronize();return;}
    auto cb=current_;std::size_t ce=cb;int depth=1;while(ce<tokens_.size()&&depth){if(tokens_[ce].kind==TokenKind::LeftParen)++depth;else if(tokens_[ce].kind==TokenKind::RightParen)--depth;if(depth)++ce;}
    if(depth){runtimeError(peek(),"unterminated while condition");return;}
    auto body=ce+1;auto after=statementEnd(body);current_=after;std::size_t iterations=0;
    ++loopDepth_;
    while(!returned_&&!diagnostics_.hasErrors()&&truthy(evaluateRange(cb,ce))){
        if(++iterations>1000000){runtimeError(tokens_[cb],"while loop exceeded 1000000 iterations");break;}
        ++loopIterations_;
        current_=body;executeStatement();if(break_){break_=false;break;}continue_=false;
    }
    --loopDepth_;
    current_=after;
}
void Interpreter::executeLoop(){
    const auto loopToken = advance();
    const auto body = current_;
    const auto after = statementEnd(body);
    std::size_t iterations = 0;
    ++loopDepth_;
    while (!returned_ && !diagnostics_.hasErrors()) {
        if (++iterations > 1000000) {
            runtimeError(loopToken, "loop exceeded 1000000 iterations; use 'break' to exit");
            break;
        }
        ++loopIterations_;
        current_ = body;
        executeStatement();
        if (break_) { break_ = false; break; }
        continue_ = false;
    }
    --loopDepth_;
    current_ = after;
}

void Interpreter::executeForIncrement(std::size_t begin,std::size_t end){
    if(begin>=end)return;
    auto save=current_;current_=begin;
    if(peek().kind==TokenKind::Identifier){
        auto name=advance();auto op=advance();auto rhs=expression();auto* var=resolve(name.lexeme);
        if(!var)runtimeError(name,"assignment to unknown variable '"+name.lexeme+"'");
        else if(!var->mutableValue)runtimeError(name,"cannot assign to immutable variable '"+name.lexeme+"'");
        else if(op.kind==TokenKind::Equal)var->value=std::move(rhs);
        else {Token base=op;base.kind=op.kind==TokenKind::PlusEqual?TokenKind::Plus:op.kind==TokenKind::MinusEqual?TokenKind::Minus:op.kind==TokenKind::StarEqual?TokenKind::Star:TokenKind::Slash;var->value=applyBinary(base,var->value,std::move(rhs));}
    }else runtimeError(peek(),"unsupported for-loop increment expression");
    current_=save;
}
void Interpreter::executeFor(){
    const Token forToken = advance();
    if(!consume(TokenKind::LeftParen,"expected '(' after for"))return;

    // REV8 for-in form. Keep the original C-style for loop below intact.
    if (check(TokenKind::Identifier) && peek(1).kind == TokenKind::Identifier &&
        peek(1).lexeme == "in") {
        const Token variableToken = advance();
        advance(); // `in`
        const auto iterableBegin = current_;
        std::size_t iterableEnd = iterableBegin;
        int parenDepth = 0, bracketDepth = 0, braceDepth = 0;
        while (!atEnd()) {
            const auto kind = peek().kind;
            if (kind == TokenKind::RightParen && parenDepth == 0 &&
                bracketDepth == 0 && braceDepth == 0) break;
            if (kind == TokenKind::LeftParen) ++parenDepth;
            else if (kind == TokenKind::RightParen && parenDepth > 0) --parenDepth;
            else if (kind == TokenKind::LeftBracket) ++bracketDepth;
            else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
            else if (kind == TokenKind::LeftBrace) ++braceDepth;
            else if (kind == TokenKind::RightBrace && braceDepth > 0) --braceDepth;
            advance();
            iterableEnd = current_;
        }
        if (!consume(TokenKind::RightParen, "expected ')' after for-in iterable")) return;
        const auto iterable = evaluateRange(iterableBegin, iterableEnd);
        const auto body = current_;
        const auto after = statementEnd(body);
        std::vector<RuntimeValue> arrayItems;
        std::vector<std::size_t> stringOffsets;
        const std::string* stringItems = nullptr;
        if (const auto* array = std::get_if<std::shared_ptr<ArrayObject>>(&iterable)) {
            if (*array) arrayItems = (*array)->values;
        } else if ((stringItems = std::get_if<std::string>(&iterable)) != nullptr) {
            stringOffsets = utf8Offsets(*stringItems);
        } else {
            runtimeError(forToken, "for-in iterable must be an array or string");
            current_ = after;
            return;
        }

        scopes_.emplace_back();
        scopes_.back().emplace(variableToken.lexeme,
            Variable{std::int64_t{0}, false, variableToken.location});
        auto& loopVariable = scopes_.back().at(variableToken.lexeme);
        std::size_t iterations = 0;
        ++loopDepth_;
        const std::size_t count = stringItems ? (stringOffsets.empty() ? 0 : stringOffsets.size() - 1)
                                               : arrayItems.size();
        for (std::size_t i = 0; i < count && !returned_ && !diagnostics_.hasErrors(); ++i) {
            if (++iterations > 1000000) {
                runtimeError(forToken, "for-in loop exceeded 1000000 iterations");
                break;
            }
            ++loopIterations_;
            if (stringItems) {
                const auto begin = stringOffsets[i];
                const auto length = stringOffsets[i + 1] - begin;
                loopVariable.value = stringItems->substr(begin, length);
            } else {
                loopVariable.value = arrayItems[i];
            }
            current_ = body;
            // The for-in variable and the explicit body block share the loop scope,
            // matching the semantic analyzer's lexical scope model.
            if (match(TokenKind::LeftBrace)) executeBlock(false);
            else executeStatement();
            if (break_) { break_ = false; break; }
            continue_ = false;
        }
        --loopDepth_;
        current_ = after;
        if (scopes_.size() > 1) scopes_.pop_back();
        return;
    }

    // Existing C-style for loop.
    scopes_.emplace_back();
    if(check(TokenKind::KwLet)||check(TokenKind::KwVar))executeVariable();
    else if(!match(TokenKind::Semicolon)){runtimeError(peek(),"expected loop initializer or ';'");scopes_.pop_back();return;}
    auto condBegin=current_;while(!atEnd()&&!check(TokenKind::Semicolon))advance();auto condEnd=current_;
    if(!consume(TokenKind::Semicolon,"expected ';' after for condition")){scopes_.pop_back();return;}
    auto incBegin=current_;while(!atEnd()&&!check(TokenKind::RightParen))advance();auto incEnd=current_;
    if(!consume(TokenKind::RightParen,"expected ')' after for clauses")){scopes_.pop_back();return;}
    auto body=current_;auto after=statementEnd(body);std::size_t iterations=0;
    auto condition=[&](){return condBegin==condEnd?true:truthy(evaluateRange(condBegin,condEnd));};
    ++loopDepth_;
    while(!returned_&&!diagnostics_.hasErrors()&&condition()){
        if(++iterations>1000000){runtimeError(tokens_[body],"for loop exceeded 1000000 iterations");break;}
        ++loopIterations_;
        current_=body;executeStatement();
        if(break_){break_=false;break;}
        continue_=false;
        executeForIncrement(incBegin,incEnd);
    }
    --loopDepth_;
    current_=after;if(scopes_.size()>1)scopes_.pop_back();
}
void Interpreter::executeMatch() {
    const Token matchToken = advance();
    if (!consume(TokenKind::LeftParen, "expected '(' after match")) return;
    const RuntimeValue selector = expression();
    if (!std::holds_alternative<std::int64_t>(selector) &&
        !std::holds_alternative<std::string>(selector)) {
        runtimeError(matchToken, "match value must be an integer or string");
        synchronize();
        return;
    }
    if (!consume(TokenKind::RightParen, "expected ')' after match value") ||
        !consume(TokenKind::LeftBrace, "expected '{' before match arms")) return;

    std::size_t selectedBegin = tokens_.size();
    std::size_t defaultBegin = tokens_.size();
    std::size_t afterMatch = current_;
    while (!atEnd() && !check(TokenKind::RightBrace)) {
        const Token pattern = peek();
        const std::size_t patternBegin = current_;
        const bool isDefault = pattern.kind == TokenKind::Identifier && pattern.lexeme == "_";
        if (match(TokenKind::Minus)) {
            if (!consume(TokenKind::Integer, "expected integer after '-' in match pattern")) return;
        } else if (!isDefault && !match(TokenKind::Integer) && !match(TokenKind::String)) {
            runtimeError(pattern, "match arm must use an integer, string, or '_' pattern");
            synchronize();
            return;
        } else if (isDefault) {
            advance();
        }
        const std::size_t patternEnd = current_;
        if (!consume(TokenKind::FatArrow, "expected '=>' after match pattern")) return;
        const std::size_t bodyBegin = current_;
        const std::size_t bodyEnd = statementEnd(bodyBegin);
        if (bodyBegin >= tokens_.size() || tokens_[bodyBegin].kind != TokenKind::LeftBrace ||
            bodyEnd <= bodyBegin) {
            runtimeError(pattern, "match arm body must be a block");
            return;
        }

        bool matches = false;
        if (isDefault) {
            defaultBegin = bodyBegin;
        } else {
            const RuntimeValue candidate = evaluateRange(patternBegin, patternEnd);
            if (selector.index() == candidate.index()) matches = selector == candidate;
        }
        if (matches && selectedBegin == tokens_.size()) selectedBegin = bodyBegin;
        current_ = bodyEnd;
        match(TokenKind::Comma);
        match(TokenKind::Semicolon);
    }
    if (!consume(TokenKind::RightBrace, "expected '}' after match arms")) return;
    afterMatch = current_;
    if (selectedBegin == tokens_.size()) selectedBegin = defaultBegin;
    if (selectedBegin != tokens_.size()) {
        current_ = selectedBegin;
        executeStatement();
    }
    current_ = afterMatch;
}

void Interpreter::executeBreakContinue(bool isBreak){
    auto token=advance(); consume(TokenKind::Semicolon,"expected ';' after loop control");
    if(loopDepth_==0){runtimeError(token,isBreak?"'break' can only be used inside a loop":"'continue' can only be used inside a loop");return;}
    if(isBreak)break_=true;else continue_=true;
}
RuntimeValue Interpreter::expression(){return logicalOr();}
RuntimeValue Interpreter::logicalOr(){
    auto v=logicalAnd();
    while(match(TokenKind::OrOr)){
        const bool left=truthy(v); const bool old=suppressInput_;
        if(left)suppressInput_=true;
        auto right=logicalAnd(); suppressInput_=old;
        v=left||truthy(right);
    }
    return v;
}
RuntimeValue Interpreter::logicalAnd(){
    auto v=equality();
    while(match(TokenKind::AndAnd)){
        const bool left=truthy(v); const bool old=suppressInput_;
        if(!left)suppressInput_=true;
        auto right=equality(); suppressInput_=old;
        v=left&&truthy(right);
    }
    return v;
}
RuntimeValue Interpreter::equality(){auto v=comparison();while(match(TokenKind::EqualEqual)||match(TokenKind::BangEqual)){auto op=tokens_[current_-1];auto r=comparison();bool eq=false;if(v.index()==r.index())eq=v==r;else if(isNumeric(v)&&isNumeric(r))eq=toNumber(v,op)==toNumber(r,op);v=(op.kind==TokenKind::EqualEqual)?eq:!eq;}return v;}
RuntimeValue Interpreter::comparison(){
    auto v=term();
    while(match(TokenKind::Less)||match(TokenKind::LessEqual)||match(TokenKind::Greater)||match(TokenKind::GreaterEqual)){
        auto op=tokens_[current_-1]; auto r=term(); bool result=false;
        if(isNumeric(v)&&isNumeric(r)){
            const double a=toNumber(v,op), b=toNumber(r,op);
            switch(op.kind){case TokenKind::Less:result=a<b;break;case TokenKind::LessEqual:result=a<=b;break;case TokenKind::Greater:result=a>b;break;default:result=a>=b;break;}
        } else if(std::holds_alternative<std::string>(v)&&std::holds_alternative<std::string>(r)) {
            const auto& a=std::get<std::string>(v); const auto& b=std::get<std::string>(r);
            switch(op.kind){case TokenKind::Less:result=a<b;break;case TokenKind::LessEqual:result=a<=b;break;case TokenKind::Greater:result=a>b;break;default:result=a>=b;break;}
        } else {runtimeError(op,"comparison requires two numbers or two strings");return false;}
        v=result;
    }
    return v;
}
RuntimeValue Interpreter::term(){auto v=factor();while(match(TokenKind::Plus)||match(TokenKind::Minus)){auto op=tokens_[current_-1];v=applyBinary(op,std::move(v),factor());}return v;}
RuntimeValue Interpreter::factor(){auto v=unary();while(match(TokenKind::Star)||match(TokenKind::Slash)||match(TokenKind::Percent)){auto op=tokens_[current_-1];v=applyBinary(op,std::move(v),unary());}return v;}
RuntimeValue Interpreter::unary(){if(match(TokenKind::Bang)){return !truthy(unary());}if(match(TokenKind::Minus)){auto op=tokens_[current_-1];auto v=unary();if(!isNumeric(v)){runtimeError(op,"unary '-' requires a numeric value");return std::int64_t{0};}if(std::holds_alternative<std::int64_t>(v)){const auto n=std::get<std::int64_t>(v);if(n==std::numeric_limits<std::int64_t>::min()){runtimeError(op,"integer arithmetic overflow");return std::int64_t{0};}return -n;}return -std::get<double>(v);}return primary();}
RuntimeValue Interpreter::primary(){
    if(match(TokenKind::Integer)){try{return static_cast<std::int64_t>(std::stoll(tokens_[current_-1].lexeme));}catch(...){runtimeError(tokens_[current_-1],"integer literal is out of range");return std::int64_t{0};}}
    if(match(TokenKind::Float)){try{return std::stod(tokens_[current_-1].lexeme);}catch(...){runtimeError(tokens_[current_-1],"invalid float literal");return 0.0;}}
    if(match(TokenKind::String)){const auto& t=tokens_[current_-1];std::string v;auto raw=t.lexeme.substr(1,t.lexeme.size()>=2?t.lexeme.size()-2:0);for(std::size_t i=0;i<raw.size();++i){if(raw[i]=='\\'&&i+1<raw.size()){char n=raw[++i];switch(n){case 'n':v+='\n';break;case 't':v+='\t';break;case 'r':v+='\r';break;case '"':v+='"';break;case '\\':v+='\\';break;default:v+=n;}}else v+=raw[i];}return v;}
    if(match(TokenKind::KwTrue)) return true;
    if(match(TokenKind::KwFalse)) return false;
    if(match(TokenKind::LeftParen)){auto v=expression();consume(TokenKind::RightParen,"expected ')' after expression");return v;}
    if(match(TokenKind::LeftBracket)) {
        auto a=std::make_shared<ArrayObject>();
        if(!check(TokenKind::RightBracket)){do{a->values.push_back(expression());}while(match(TokenKind::Comma));}
        consume(TokenKind::RightBracket,"expected ']' after array literal"); return a;
    }
    if(match(TokenKind::Identifier)){
        auto name=tokens_[current_-1];
        std::size_t look=current_; std::string qualified=name.lexeme;
        while(look+1<tokens_.size()&&tokens_[look].kind==TokenKind::Dot&&tokens_[look+1].kind==TokenKind::Identifier){qualified+="."+tokens_[look+1].lexeme;look+=2;}
        if(look<tokens_.size()&&tokens_[look].kind==TokenKind::LeftParen){while(current_<look){advance();advance();name.lexeme+="."+tokens_[current_-1].lexeme;}}
        else if(enumTypes_.contains(name.lexeme)&&look==current_+2&&tokens_[current_].kind==TokenKind::Dot){advance();Token variant=advance();const auto& vs=enumTypes_.at(name.lexeme);if(std::find(vs.begin(),vs.end(),variant.lexeme)==vs.end()){runtimeError(variant,"unknown enum variant '"+variant.lexeme+"'");return std::int64_t{0};}return EnumValue{name.lexeme,variant.lexeme};}
        else if(structTypes_.contains(name.lexeme)&&check(TokenKind::LeftBrace)){
            advance();auto obj=std::make_shared<StructObject>();obj->type=name.lexeme;const auto& def=structTypes_.at(name.lexeme);
            if(!check(TokenKind::RightBrace)){do{Token field=advance();if(field.kind!=TokenKind::Identifier){runtimeError(field,"expected structure field name");return std::int64_t{0};}consume(TokenKind::Colon,"expected ':' after field name");auto val=expression();auto fieldDef=std::find_if(def.fields.begin(),def.fields.end(),[&](const TypeField& f){return f.name==field.lexeme;});if(fieldDef==def.fields.end()){runtimeError(field,"unknown field '"+field.lexeme+"'");return std::int64_t{0};}
                const auto& expected=fieldDef->type;
                if(!valueMatchesType(expected,val)){runtimeError(field,"type mismatch for field '"+field.lexeme+"': expected "+expected);return std::int64_t{0};}
                if(obj->fields.contains(field.lexeme)){runtimeError(field,"duplicate field '"+field.lexeme+"'");return std::int64_t{0};}obj->fields.emplace(field.lexeme,std::move(val));}while(match(TokenKind::Comma));}
            consume(TokenKind::RightBrace,"expected '}' after structure initializer");for(const auto& f:def.fields)if(!obj->fields.contains(f.name)){runtimeError(name,"missing structure field '"+f.name+"'");return std::int64_t{0};}return obj;
        }
        if(match(TokenKind::LeftParen)){
            if(name.lexeme=="input") {consume(TokenKind::RightParen,"input() takes no arguments");if(suppressInput_)return std::string{};std::string line;std::getline(input_,line);return line;}
            std::vector<RuntimeValue> args;
            if(!check(TokenKind::RightParen)){do{args.push_back(expression());}while(match(TokenKind::Comma));}
            consume(TokenKind::RightParen,"expected ')' after function arguments");

            const auto builtinError = [&](const std::string& message) -> RuntimeValue {
                runtimeError(name, message);
                return std::int64_t{0};
            };
            const auto numeric = [&](std::size_t index, const char* functionName, double& value) {
                if (index >= args.size() || !isNumeric(args[index])) {
                    runtimeError(name, std::string(functionName) + " expects numeric arguments");
                    return false;
                }
                value = toNumber(args[index], name);
                return true;
            };
            const auto stringArg = [&](std::size_t index, const char* functionName, std::string& value) {
                if (index >= args.size() || !std::holds_alternative<std::string>(args[index])) {
                    runtimeError(name, std::string(functionName) + " expects string arguments");
                    return false;
                }
                value = std::get<std::string>(args[index]);
                return true;
            };
            const auto builtin = name.lexeme;
            if (builtin.rfind("orbit.profiler.", 0) == 0) {
                const std::string method = builtin.substr(15);
                if (!args.empty()) return builtinError(builtin + " expects no arguments");
                if (method == "statements") return static_cast<std::int64_t>(statementsExecuted_);
                if (method == "function_calls") return static_cast<std::int64_t>(functionCalls_);
                if (method == "loop_iterations") return static_cast<std::int64_t>(loopIterations_);
                if (method == "max_call_depth") return static_cast<std::int64_t>(maxCallDepth_);
                if (method == "elapsed_ms") return elapsedMilliseconds();
                if (method == "reset") { resetProfiler(); return std::int64_t{0}; }
                if (method == "report") {
                    const auto memory = estimatedRuntimeMemoryBytes() + assetEngine_.estimatedMemoryBytes() + graphics_.estimatedMemoryBytes();
                    output_ << "ORBIT PROFILER 0.1\n"
                            << "  elapsed_ms: " << elapsedMilliseconds() << '\n'
                            << "  statements: " << statementsExecuted_ << '\n'
                            << "  function_calls: " << functionCalls_ << '\n'
                            << "  loop_iterations: " << loopIterations_ << '\n'
                            << "  max_call_depth: " << maxCallDepth_ << '\n'
                            << "  estimated_memory_bytes: " << memory << '\n'
                            << "  memory_warning_limit_bytes: " << resourceWarningLimitBytes_ << '\n'
                            << "  memory_warning_exceeded: " << (resourceWarningLimitBytes_ != 0 && memory > resourceWarningLimitBytes_ ? "true" : "false") << '\n';
                    return std::int64_t{0};
                }
                return builtinError("unknown ORBIT profiler method '" + method + "'");
            }
            if (builtin.rfind("orbit.resources.", 0) == 0) {
                const std::string method = builtin.substr(16);
                if (method == "set_warning_limit") {
                    if (args.size() != 1) return builtinError("orbit.resources.set_warning_limit expects one byte count (0 disables warnings)");
                    const auto limit = exactInt64(args[0]);
                    if (!limit || *limit < 0 || *limit > 1099511627776ll ||
                        static_cast<std::uint64_t>(*limit) > std::numeric_limits<std::size_t>::max())
                        return builtinError("resource warning limit is outside the supported byte range");
                    resourceWarningLimitBytes_ = static_cast<std::size_t>(*limit);
                    return true;
                }
                if (!args.empty()) return builtinError(builtin + " expects no arguments");
                if (method == "asset_count") return static_cast<std::int64_t>(assetEngine_.assetCount());
                if (method == "instance_count") return static_cast<std::int64_t>(assetEngine_.instanceCount());
                if (method == "vertex_count") return static_cast<std::int64_t>(assetEngine_.totalVertexCount());
                if (method == "triangle_count") return static_cast<std::int64_t>(assetEngine_.totalTriangleCount());
                if (method == "window_count") return static_cast<std::int64_t>(graphics_.windowCount());
                if (method == "estimated_bytes") {
                    const auto bytes = estimatedRuntimeMemoryBytes() + assetEngine_.estimatedMemoryBytes() + graphics_.estimatedMemoryBytes();
                    return static_cast<std::int64_t>(std::min<std::size_t>(bytes, static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())));
                }
                if (method == "warning_limit") return static_cast<std::int64_t>(resourceWarningLimitBytes_);
                if (method == "warning_exceeded") {
                    if (resourceWarningLimitBytes_ == 0) return false;
                    const auto bytes = estimatedRuntimeMemoryBytes() + assetEngine_.estimatedMemoryBytes() + graphics_.estimatedMemoryBytes();
                    return bytes > resourceWarningLimitBytes_;
                }
                return builtinError("unknown ORBIT resource method '" + method + "'");
            }
            if (builtin == "type_of" || builtin == "is_number" || builtin == "is_string" || builtin == "is_bool" || builtin == "is_empty" || builtin == "is_finite" || builtin == "is_nan" || builtin == "is_infinite" || builtin == "is_even" || builtin == "is_odd" || builtin == "sign") {
                if(args.size()!=1) return builtinError(builtin+" expects 1 argument");
                if(builtin=="type_of") {
                    if(std::holds_alternative<std::int64_t>(args[0])) return std::string("int");
                    if(std::holds_alternative<double>(args[0])) return std::string("float");
                    if(std::holds_alternative<bool>(args[0])) return std::string("bool");
                    if(std::holds_alternative<std::string>(args[0])) return std::string("string");
                    if(std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) return std::string("array");
                    if(std::holds_alternative<std::shared_ptr<StructObject>>(args[0])) return std::get<std::shared_ptr<StructObject>>(args[0])->type;
                    return std::get<EnumValue>(args[0]).type;
                }
                if(builtin=="is_number") return isNumeric(args[0]);
                if(builtin=="is_string") return std::holds_alternative<std::string>(args[0]);
                if(builtin=="is_bool") return std::holds_alternative<bool>(args[0]);
                if(builtin=="is_empty") return (std::holds_alternative<std::string>(args[0]) && std::get<std::string>(args[0]).empty()) || (std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0]) && std::get<std::shared_ptr<ArrayObject>>(args[0])->values.empty());
                if(builtin=="is_finite") return isNumeric(args[0]) && std::isfinite(toNumber(args[0], name));
                if(builtin=="is_nan") return isNumeric(args[0]) && std::isnan(toNumber(args[0], name));
                if(builtin=="is_infinite") return isNumeric(args[0]) && std::isinf(toNumber(args[0], name));
                if(!isNumeric(args[0])) return builtinError(builtin + " expects a numeric argument");
                const double numericValue = toNumber(args[0], name);
                if(builtin=="is_even") return std::fmod(std::fabs(std::trunc(numericValue)), 2.0) == 0.0;
                if(builtin=="is_odd") return std::fmod(std::fabs(std::trunc(numericValue)), 2.0) == 1.0;
                return static_cast<std::int64_t>((numericValue > 0.0) - (numericValue < 0.0));
            }
            if (builtin == "is_ascii" || builtin == "is_alpha" || builtin == "is_digit" || builtin == "is_alnum" || builtin == "is_whitespace") {
                if (args.size() != 1 || !std::holds_alternative<std::string>(args[0])) return builtinError(builtin + " expects one string argument");
                const auto& text = std::get<std::string>(args[0]);
                if (builtin == "is_ascii") return std::all_of(text.begin(), text.end(), [](unsigned char c) { return c < 0x80u; });
                if (builtin == "is_alpha") return allUtf8CodePoints(text, unicodeLetter);
                if (builtin == "is_digit") return allUtf8CodePoints(text, unicodeDigit);
                if (builtin == "is_alnum") return allUtf8CodePoints(text, [](std::uint32_t cp) { return unicodeLetter(cp) || unicodeDigit(cp); });
                return allUtf8CodePoints(text, unicodeWhitespace);
            }
            if (builtin == "trim" || builtin == "trim_start" || builtin == "trim_end" || builtin == "reverse") {
                if (args.size() != 1) return builtinError(builtin + " expects 1 argument");
                if (builtin == "reverse" && std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) {
                    const auto& source = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                    auto result = std::make_shared<ArrayObject>();
                    result->values.assign(source.rbegin(), source.rend());
                    return result;
                }
                if (!std::holds_alternative<std::string>(args[0])) return builtinError(builtin + " expects a string" + (builtin == "reverse" ? " or array" : ""));
                std::string value = std::get<std::string>(args[0]);
                if (builtin == "reverse") return utf8Reverse(value);
                if (builtin == "trim") return trimUtf8(value, true, true);
                if (builtin == "trim_start") return trimUtf8(value, true, false);
                return trimUtf8(value, false, true);
            }
            if (builtin == "substring" || builtin == "char_at") {
                const std::size_t expected = builtin == "substring" ? 3 : 2;
                if (args.size() != expected || !std::holds_alternative<std::string>(args[0]))
                    return builtinError(builtin + (builtin == "substring" ? " expects text, start, length" : " expects text and index"));
                const auto start = exactInt64(args[1]);
                if (!start || *start < 0) return builtinError(builtin + " index must be a non-negative integer");
                const auto offsets = utf8Offsets(std::get<std::string>(args[0]));
                const std::size_t characters = offsets.size() - 1;
                if (static_cast<std::uint64_t>(*start) > characters) return builtinError(builtin + " index is out of range");
                std::size_t end = static_cast<std::size_t>(*start) + 1;
                if (builtin == "substring") {
                    const auto length = exactInt64(args[2]);
                    if (!length || *length < 0) return builtinError("substring length must be a non-negative integer");
                    if (static_cast<std::uint64_t>(*length) > characters - static_cast<std::size_t>(*start)) return builtinError("substring range is out of bounds");
                    end = static_cast<std::size_t>(*start) + static_cast<std::size_t>(*length);
                } else if (static_cast<std::size_t>(*start) == characters) {
                    return builtinError("char_at index is out of range");
                }
                const auto& source = std::get<std::string>(args[0]);
                return source.substr(offsets[static_cast<std::size_t>(*start)], offsets[end] - offsets[static_cast<std::size_t>(*start)]);
            }
            if (builtin == "split") {
                if (args.size() != 2 || !std::holds_alternative<std::string>(args[0]) || !std::holds_alternative<std::string>(args[1]))
                    return builtinError("split expects text and a non-empty separator");
                const auto& source = std::get<std::string>(args[0]);
                const auto& separator = std::get<std::string>(args[1]);
                if (separator.empty()) return builtinError("split separator cannot be empty");
                auto result = std::make_shared<ArrayObject>();
                std::size_t begin = 0;
                while (true) {
                    if (result->values.size() >= 1000000u) return builtinError("split result exceeds 1000000 elements");
                    const auto found = source.find(separator, begin);
                    if (found == std::string::npos) { result->values.emplace_back(source.substr(begin)); break; }
                    result->values.emplace_back(source.substr(begin, found - begin));
                    begin = found + separator.size();
                }
                return result;
            }
            if (builtin == "join") {
                if (args.size() != 2 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0]) || !std::holds_alternative<std::string>(args[1]))
                    return builtinError("join expects an array and a separator string");
                const auto& values = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                const auto& separator = std::get<std::string>(args[1]);
                std::string result;
                for (std::size_t i = 0; i < values.size(); ++i) {
                    if (i) result += separator;
                    result += valueToString(values[i]);
                    if (result.size() > 16u * 1024u * 1024u) return builtinError("join result exceeds 16 MiB");
                }
                return result;
            }
            if (builtin == "array_slice" || builtin == "array_concat") {
                if (builtin == "array_slice") {
                    if (args.size() != 3 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) return builtinError("array_slice expects an array, start, and end");
                    const auto start = exactInt64(args[1]); const auto end = exactInt64(args[2]);
                    const auto& values = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                    if (!start || !end || *start < 0 || *end < *start || static_cast<std::uint64_t>(*end) > values.size()) return builtinError("array_slice range must satisfy 0 <= start <= end <= array length");
                    auto result = std::make_shared<ArrayObject>();
                    result->values.assign(values.begin() + *start, values.begin() + *end);
                    return result;
                }
                if (args.size() != 2 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0]) || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[1])) return builtinError("array_concat expects two arrays");
                const auto& left = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                const auto& right = std::get<std::shared_ptr<ArrayObject>>(args[1])->values;
                if (left.size() > 1000000u || right.size() > 1000000u - left.size()) return builtinError("array_concat result exceeds 1000000 elements");
                auto result = std::make_shared<ArrayObject>();
                result->values.reserve(left.size() + right.size());
                result->values.insert(result->values.end(), left.begin(), left.end());
                result->values.insert(result->values.end(), right.begin(), right.end());
                return result;
            }
            if (builtin == "array_sort") {
                if (args.size() != 1 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0]))
                    return builtinError("array_sort expects one array argument");
                const auto& source = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                auto result = std::make_shared<ArrayObject>();
                result->values = source;
                if (result->values.size() > 1000000u) return builtinError("array_sort input exceeds 1000000 elements");
                if (result->values.empty()) return result;
                const bool numericValues = std::all_of(result->values.begin(), result->values.end(), [this](const RuntimeValue& v) { return isNumeric(v); });
                const bool stringValues = std::all_of(result->values.begin(), result->values.end(), [](const RuntimeValue& v) { return std::holds_alternative<std::string>(v); });
                if (!numericValues && !stringValues)
                    return builtinError("array_sort supports arrays containing only numbers or only strings");
                if (numericValues) {
                    std::stable_sort(result->values.begin(), result->values.end(), [&](const RuntimeValue& a, const RuntimeValue& b) {
                        return toNumber(a, name) < toNumber(b, name);
                    });
                } else {
                    std::stable_sort(result->values.begin(), result->values.end(), [](const RuntimeValue& a, const RuntimeValue& b) {
                        return std::get<std::string>(a) < std::get<std::string>(b);
                    });
                }
                return result;
            }
            if (builtin == "array_find") {
                if (args.size() != 2 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0]))
                    return builtinError("array_find expects an array and a value");
                const auto& values = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                for (std::size_t i = 0; i < values.size(); ++i) {
                    if (values[i] == args[1] || (isNumeric(values[i]) && isNumeric(args[1]) && toNumber(values[i], name) == toNumber(args[1], name)))
                        return static_cast<std::int64_t>(i);
                }
                return static_cast<std::int64_t>(-1);
            }
            if (builtin == "array_map" || builtin == "array_filter") {
                if (args.size() != 2 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0]) ||
                    !std::holds_alternative<std::string>(args[1]))
                    return builtinError(builtin + " expects an array and a function name string");
                const auto& source = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                const auto& callbackName = std::get<std::string>(args[1]);
                if (source.size() > 1000000u) return builtinError(builtin + " input exceeds 1000000 elements");
                const auto callback = functions_.find(callbackName);
                if (callback == functions_.end()) return builtinError(builtin + " callback function '" + callbackName + "' was not found");
                if (callback->second.parameters.size() != 1)
                    return builtinError(builtin + " callback '" + callbackName + "' must accept exactly one parameter");
                if (callback->second.returnType == "void")
                    return builtinError(builtin + " callback '" + callbackName + "' must return a value");
                auto result = std::make_shared<ArrayObject>();
                result->values.reserve(source.size());
                for (const auto& item : source) {
                    const RuntimeValue mapped = callFunction(callback->second, {item}, name);
                    if (diagnostics_.hasErrors()) return std::int64_t{0};
                    if (builtin == "array_map") result->values.push_back(mapped);
                    else if (truthy(mapped)) result->values.push_back(item);
                }
                return result;
            }
            if (builtin == "index_of") {
                if(args.size()!=2) return builtinError("index_of expects 2 arguments");
                if(std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) {
                    const auto& values=std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                    for(std::size_t i=0;i<values.size();++i) if(values[i]==args[1]||(isNumeric(values[i])&&isNumeric(args[1])&&toNumber(values[i],name)==toNumber(args[1],name))) return static_cast<std::int64_t>(i);
                    return static_cast<std::int64_t>(-1);
                }
                if(!std::holds_alternative<std::string>(args[0])||!std::holds_alternative<std::string>(args[1])) return builtinError("index_of expects two strings or an array and a value");
                const auto& source = std::get<std::string>(args[0]);
                const auto& needle = std::get<std::string>(args[1]);
                const auto offsets = utf8Offsets(source);
                std::size_t pos = source.find(needle);
                while (pos != std::string::npos && !std::binary_search(offsets.begin(), offsets.end(), pos))
                    pos = source.find(needle, pos + 1);
                if (pos == std::string::npos) return static_cast<std::int64_t>(-1);
                const auto found = std::lower_bound(offsets.begin(), offsets.end(), pos);
                return static_cast<std::int64_t>(std::distance(offsets.begin(), found));
            }
            if (builtin == "last_index_of") {
                if (args.size() != 2) return builtinError("last_index_of expects 2 arguments");
                if (std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) {
                    const auto& values = std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                    for (std::size_t i = values.size(); i > 0; --i) {
                        const auto& value = values[i - 1];
                        if (value == args[1] || (isNumeric(value) && isNumeric(args[1]) && toNumber(value, name) == toNumber(args[1], name)))
                            return static_cast<std::int64_t>(i - 1);
                    }
                    return static_cast<std::int64_t>(-1);
                }
                if (!std::holds_alternative<std::string>(args[0]) || !std::holds_alternative<std::string>(args[1]))
                    return builtinError("last_index_of expects two strings or an array and a value");
                const auto& source = std::get<std::string>(args[0]);
                const auto& needle = std::get<std::string>(args[1]);
                const auto offsets = utf8Offsets(source);
                if (needle.empty()) return static_cast<std::int64_t>(offsets.size() - 1);
                std::size_t pos = source.rfind(needle);
                while (pos != std::string::npos && !std::binary_search(offsets.begin(), offsets.end(), pos)) {
                    if (pos == 0) return static_cast<std::int64_t>(-1);
                    pos = source.rfind(needle, pos - 1);
                }
                if (pos == std::string::npos) return static_cast<std::int64_t>(-1);
                const auto found = std::lower_bound(offsets.begin(), offsets.end(), pos);
                return static_cast<std::int64_t>(std::distance(offsets.begin(), found));
            }
            if (builtin == "repeat") {
                if(args.size()!=2 || !std::holds_alternative<std::string>(args[0]) || !isNumeric(args[1])) return builtinError("repeat expects a string and a count");
                const double requestedCount = toNumber(args[1], name);
                if (!std::isfinite(requestedCount)) return builtinError("repeat count must be finite");
                auto count=static_cast<std::int64_t>(std::clamp(requestedCount, 0.0, 10000.0));
                std::string out; const auto& value=std::get<std::string>(args[0]); if(value.size()*static_cast<std::size_t>(count)>1024*1024) return builtinError("repeat result exceeds 1 MiB");
                for(std::int64_t i=0;i<count;++i) out+=value;
                return out;
            }
            if (builtin == "clamp") {
                if(args.size()!=3 || !isNumeric(args[0]) || !isNumeric(args[1]) || !isNumeric(args[2])) return builtinError("clamp expects 3 numeric arguments");
                double value=toNumber(args[0],name), low=toNumber(args[1],name), high=toNumber(args[2],name);
                if(low>high) return builtinError("clamp minimum must not exceed maximum");
                return std::clamp(value,low,high);
            }
            if (builtin == "sin" || builtin == "cos" || builtin == "tan" || builtin == "asin" || builtin == "acos" || builtin == "atan" || builtin == "log" || builtin == "log10" || builtin == "exp" || builtin == "degrees" || builtin == "radians") {
                if (args.size() != 1 || !isNumeric(args[0])) return builtinError(builtin + " expects one numeric argument");
                const double value = toNumber(args[0], name);
                double result = 0.0;
                if (builtin == "sin") result = std::sin(value);
                else if (builtin == "cos") result = std::cos(value);
                else if (builtin == "tan") result = std::tan(value);
                else if (builtin == "asin" || builtin == "acos") {
                    if (value < -1.0 || value > 1.0) return builtinError(builtin + " input must be in range -1..1");
                    result = builtin == "asin" ? std::asin(value) : std::acos(value);
                } else if (builtin == "atan") result = std::atan(value);
                else if (builtin == "log" || builtin == "log10") {
                    if (value <= 0.0) return builtinError(builtin + " input must be greater than zero");
                    result = builtin == "log" ? std::log(value) : std::log10(value);
                } else if (builtin == "exp") result = std::exp(value);
                else if (builtin == "degrees") result = value * 180.0 / 3.14159265358979323846;
                else result = value * 3.14159265358979323846 / 180.0;
                if (!std::isfinite(result)) return builtinError(builtin + " result is outside the finite numeric range");
                return result;
            }
            if (builtin == "atan2" || builtin == "hypot") {
                if (args.size() != 2 || !isNumeric(args[0]) || !isNumeric(args[1])) return builtinError(builtin + " expects two numeric arguments");
                const double a = toNumber(args[0], name), b = toNumber(args[1], name);
                const double result = builtin == "atan2" ? std::atan2(a, b) : std::hypot(a, b);
                if (!std::isfinite(result)) return builtinError(builtin + " result is outside the finite numeric range");
                return result;
            }
            if (builtin == "sin1000" || builtin == "cos1000") {
                if (args.size() != 1 || !isNumeric(args[0])) return builtinError(builtin + " expects 1 numeric angle in degrees");
                const double radians = toNumber(args[0], name) * 3.14159265358979323846 / 180.0;
                const double value = builtin == "sin1000" ? std::sin(radians) : std::cos(radians);
                return static_cast<std::int64_t>(std::llround(value * 1000.0));
            }
            if (builtin == "lerp") {
                if (args.size() != 3 || !isNumeric(args[0]) || !isNumeric(args[1]) || !isNumeric(args[2])) return builtinError("lerp expects 3 numeric arguments");
                const double a = toNumber(args[0], name), b = toNumber(args[1], name), t = toNumber(args[2], name);
                return a + (b - a) * t;
            }
            if (builtin == "map_range") {
                if (args.size() != 5) return builtinError("map_range expects value, input_min, input_max, output_min, output_max");
                for (const auto& arg : args) if (!isNumeric(arg)) return builtinError("map_range expects numeric arguments");
                const double value = toNumber(args[0], name), inMin = toNumber(args[1], name), inMax = toNumber(args[2], name);
                const double outMin = toNumber(args[3], name), outMax = toNumber(args[4], name);
                if (inMin == inMax) return builtinError("map_range input range cannot be zero");
                return outMin + (value - inMin) * (outMax - outMin) / (inMax - inMin);
            }
            if (builtin == "random_float") {
                if(args.size()!=2 || !isNumeric(args[0]) || !isNumeric(args[1])) return builtinError("random_float expects 2 numeric arguments");
                double low=toNumber(args[0],name), high=toNumber(args[1],name); if(low>high) return builtinError("random_float minimum must not exceed maximum");
                static std::mt19937_64 generator{std::random_device{}()}; return std::uniform_real_distribution<double>(low,high)(generator);
            }
            if (builtin == "str") { if(args.size()!=1) return builtinError("str expects 1 argument"); return valueToString(args[0]); }
            if (builtin == "assert") {
                if (args.size() != 2 || !std::holds_alternative<bool>(args[0]) || !std::holds_alternative<std::string>(args[1])) return builtinError("assert expects a bool condition and a message string");
                if (!std::get<bool>(args[0])) return builtinError("assertion failed: " + std::get<std::string>(args[1]));
                return true;
            }
            if (builtin.rfind("olje_", 0) == 0) {
                const auto failOlje = [&](const std::string& error) -> RuntimeValue { return builtinError(error.empty() ? "OLJE operation failed" : error); };
                std::string error, output;
                auto requireString = [&](std::size_t i) -> const std::string& { if(i>=args.size()||!std::holds_alternative<std::string>(args[i])) throw std::runtime_error(builtin+" expects string arguments"); return std::get<std::string>(args[i]); };
                try {
                    if (builtin == "olje_parse" || builtin == "olje_stringify") { if(args.size()!=1)return failOlje(builtin+" expects one JSON string"); if(!olje::parse(requireString(0),output,&error))return failOlje(error); return output; }
                    if (builtin == "olje_valid") { if(args.size()!=1)return failOlje("olje_valid expects one JSON string"); return olje::valid(requireString(0),&error); }
                    if (builtin == "olje_get_string") { if(args.size()!=2)return failOlje("olje_get_string expects JSON and key"); if(!olje::getString(requireString(0),requireString(1),output,&error))return failOlje(error); return output; }
                    if (builtin == "olje_get_number") { if(args.size()!=2)return failOlje("olje_get_number expects JSON and key"); double value{}; if(!olje::getNumber(requireString(0),requireString(1),value,&error))return failOlje(error); return value; }
                    if (builtin == "olje_get_bool") { if(args.size()!=2)return failOlje("olje_get_bool expects JSON and key"); bool value{}; if(!olje::getBool(requireString(0),requireString(1),value,&error))return failOlje(error); return value; }
                    if (builtin == "olje_get_array" || builtin == "olje_get_object") { if(args.size()!=2)return failOlje(builtin+" expects JSON and key"); bool ok=builtin=="olje_get_array"?olje::getArray(requireString(0),requireString(1),output,&error):olje::getObject(requireString(0),requireString(1),output,&error); if(!ok)return failOlje(error); return output; }
                    if (builtin == "olje_set") { if(args.size()!=3)return failOlje("olje_set expects JSON, key and JSON value"); if(!olje::set(requireString(0),requireString(1),requireString(2),output,&error))return failOlje(error); return output; }
                    if (builtin == "olje_remove") { if(args.size()!=2)return failOlje("olje_remove expects JSON and key"); if(!olje::remove(requireString(0),requireString(1),output,&error))return failOlje(error); return output; }
                } catch (const std::runtime_error& ex) { return failOlje(ex.what()); }
                return failOlje("unknown OLJE operation '"+builtin+"'");
            }
            if (builtin == "json_escape") {
                if (args.size()!=1 || !std::holds_alternative<std::string>(args[0])) return builtinError("json_escape expects 1 string argument");
                return jsonEscape(std::get<std::string>(args[0]));
            }
            if (builtin == "json_get_string") {
                if (args.size()!=2 || !std::holds_alternative<std::string>(args[0]) || !std::holds_alternative<std::string>(args[1])) return builtinError("json_get_string expects JSON text and a key");
                return jsonStringForKey(std::get<std::string>(args[0]),std::get<std::string>(args[1]));
            }
            if (builtin == "http_get" || builtin == "http_post") {
                const std::size_t expected = builtin=="http_get" ? 1 : 2;
                if(args.size()!=expected || !std::holds_alternative<std::string>(args[0]) || (expected==2 && !std::holds_alternative<std::string>(args[1]))) return builtinError(builtin+" expects URL"+(expected==2?" and body":""));
#ifdef _WIN32
                std::string error;
                auto response=localHttpRequest(std::get<std::string>(args[0]),expected==1?"GET":"POST",expected==2?std::get<std::string>(args[1]):std::string{},error);
                if(!error.empty()) return builtinError(error);
                return response;
#else
                return builtinError("HTTP client is currently implemented for Windows builds only");
#endif
            }
            if (builtin == "file_exists" || builtin == "read_text" || builtin == "write_text" || builtin == "append_text" || builtin == "current_dir" || builtin == "sleep_ms" || builtin == "file_size" || builtin == "file_delete" || builtin == "make_dir" || builtin == "is_dir" || builtin == "is_file" || builtin == "list_dir" || builtin == "read_lines" || builtin == "write_lines" || builtin == "path_join" || builtin == "path_absolute" || builtin == "path_normalize" || builtin == "path_filename" || builtin == "path_stem" || builtin == "path_extension" || builtin == "path_parent" || builtin == "path_is_absolute" || builtin == "copy_file" || builtin == "rename_path") {
                namespace fs = std::filesystem;
                const auto toPath = [](const std::string& value) {
                    std::u8string encoded;
                    encoded.reserve(value.size());
                    for (unsigned char byte : value) encoded.push_back(static_cast<char8_t>(byte));
                    return fs::path(encoded);
                };
                const auto pathText = [](const fs::path& value) {
                    const auto encoded = value.u8string();
                    return std::string(reinterpret_cast<const char*>(encoded.data()), encoded.size());
                };
                if (builtin == "current_dir") {
                    if (!args.empty()) return builtinError("current_dir expects no arguments");
                    std::error_code ec; const auto cwd = fs::current_path(ec);
                    if (ec) return builtinError("cannot get current directory: " + ec.message());
                    return pathText(cwd);
                }
                if (builtin == "sleep_ms") {
                    if (args.size()!=1 || !isNumeric(args[0])) return builtinError("sleep_ms expects milliseconds");
                    const double requested=toNumber(args[0],name);
                    if (!std::isfinite(requested)) return builtinError("sleep_ms expects a finite duration");
                    auto ms=static_cast<std::int64_t>(std::clamp(requested,0.0,60000.0));
                    std::this_thread::sleep_for(std::chrono::milliseconds(ms)); return std::int64_t{0};
                }
                const bool pathPair = builtin == "path_join" || builtin == "copy_file" || builtin == "rename_path";
                if (args.empty() || !std::holds_alternative<std::string>(args[0])) return builtinError(builtin + " expects a path string");
                if (pathPair) {
                    if (args.size()!=2 || !std::holds_alternative<std::string>(args[1])) return builtinError(builtin + " expects two path strings");
                    const auto first = toPath(std::get<std::string>(args[0]));
                    const auto second = toPath(std::get<std::string>(args[1]));
                    if (builtin == "path_join") return pathText((first / second).lexically_normal());
                    std::error_code ec;
                    if (builtin == "copy_file") {
                        const bool copied = fs::copy_file(first, second, fs::copy_options::none, ec);
                        if (ec) return builtinError("cannot copy file: " + ec.message());
                        return copied;
                    }
                    fs::rename(first, second, ec);
                    if (ec) return builtinError("cannot rename path: " + ec.message());
                    return true;
                }
                const auto path = toPath(std::get<std::string>(args[0]));
                if (builtin == "path_filename" || builtin == "path_stem" || builtin == "path_extension" || builtin == "path_parent" || builtin == "path_normalize" || builtin == "path_is_absolute" || builtin == "path_absolute") {
                    if (args.size()!=1) return builtinError(builtin + " expects 1 argument");
                    if (builtin == "path_filename") return pathText(path.filename());
                    if (builtin == "path_stem") return pathText(path.stem());
                    if (builtin == "path_extension") return pathText(path.extension());
                    if (builtin == "path_parent") return pathText(path.parent_path());
                    if (builtin == "path_normalize") return pathText(path.lexically_normal());
                    if (builtin == "path_is_absolute") return path.is_absolute();
                    std::error_code ec; const auto absolute = fs::absolute(path, ec);
                    if (ec) return builtinError("cannot make path absolute: " + ec.message());
                    return pathText(absolute.lexically_normal());
                }
                if (builtin == "file_exists" || builtin == "is_dir" || builtin == "is_file") {
                    if (args.size()!=1) return builtinError(builtin + " expects 1 argument");
                    std::error_code ec;
                    const bool result = builtin == "file_exists" ? fs::exists(path, ec) :
                        builtin == "is_dir" ? fs::is_directory(path, ec) : fs::is_regular_file(path, ec);
                    if (ec) return builtinError("cannot inspect path: " + ec.message());
                    return result;
                }
                if (builtin == "file_size") {
                    if (args.size()!=1) return builtinError("file_size expects 1 argument");
                    std::error_code ec; const auto size=fs::file_size(path,ec);
                    if(ec) return builtinError("cannot read file size: " + ec.message());
                    if (size > static_cast<std::uintmax_t>(std::numeric_limits<std::int64_t>::max())) return builtinError("file size exceeds the integer range");
                    return static_cast<std::int64_t>(size);
                }
                if (builtin == "file_delete") {
                    if (args.size()!=1) return builtinError("file_delete expects 1 argument");
                    std::error_code ec; const bool removed=fs::remove(path,ec);
                    if(ec) return builtinError("cannot delete path: " + ec.message());
                    return removed;
                }
                if (builtin == "make_dir") {
                    if (args.size()!=1) return builtinError("make_dir expects 1 argument");
                    std::error_code ec; const bool made=fs::create_directories(path,ec);
                    if(ec) return builtinError("cannot create directory: " + ec.message());
                    if (made) return true;
                    const bool existsAsDirectory = fs::is_directory(path, ec);
                    if (ec) return builtinError("cannot inspect directory: " + ec.message());
                    return existsAsDirectory;
                }
                if (builtin == "list_dir") {
                    if (args.size()!=1) return builtinError("list_dir expects 1 argument");
                    std::error_code ec; fs::directory_iterator it(path, ec), end;
                    if (ec) return builtinError("cannot list directory: " + ec.message());
                    auto result = std::make_shared<ArrayObject>();
                    while (it != end) {
                        result->values.emplace_back(pathText(it->path().filename()));
                        it.increment(ec);
                        if (ec) return builtinError("directory listing failed: " + ec.message());
                    }
                    std::sort(result->values.begin(), result->values.end(), [](const RuntimeValue& a, const RuntimeValue& b) { return std::get<std::string>(a) < std::get<std::string>(b); });
                    return result;
                }
                if (builtin == "read_text") {
                    if (args.size()!=1) return builtinError("read_text expects 1 argument");
                    std::ifstream f(path, std::ios::binary); if(!f) return builtinError("cannot open file: " + pathText(path));
                    std::ostringstream data; data << f.rdbuf();
                    if (f.bad()) return builtinError("failed while reading file: " + pathText(path));
                    return data.str();
                }
                if (builtin == "read_lines") {
                    if (args.size()!=1) return builtinError("read_lines expects 1 argument");
                    std::ifstream f(path, std::ios::binary); if(!f) return builtinError("cannot open file: " + pathText(path));
                    auto result = std::make_shared<ArrayObject>(); std::string line;
                    while (std::getline(f, line)) { if (!line.empty() && line.back() == '\r') line.pop_back(); result->values.emplace_back(std::move(line)); }
                    if (f.bad()) return builtinError("failed while reading lines: " + pathText(path));
                    return result;
                }
                if (builtin == "write_lines") {
                    if (args.size()!=2 || !std::holds_alternative<std::shared_ptr<ArrayObject>>(args[1])) return builtinError("write_lines expects a path and an array of strings");
                    const auto& lines = std::get<std::shared_ptr<ArrayObject>>(args[1])->values;
                    for (const auto& line : lines) if (!std::holds_alternative<std::string>(line)) return builtinError("write_lines array must contain only strings");
                    std::ofstream f(path, std::ios::binary | std::ios::trunc); if(!f) return builtinError("cannot write file: " + pathText(path));
                    for (const auto& line : lines) f << std::get<std::string>(line) << '\n';
                    if (!f) return builtinError("write_lines failed: " + pathText(path));
                    return true;
                }
                if (args.size()!=2 || !std::holds_alternative<std::string>(args[1])) return builtinError(builtin + " expects path and text strings");
                std::ofstream f(path, std::ios::binary | (builtin=="append_text" ? std::ios::app : std::ios::trunc));
                if(!f) return builtinError("cannot write file: " + pathText(path));
                f << std::get<std::string>(args[1]);
                if(!f) return builtinError("write failed: " + pathText(path));
                return true;
            }
            if (builtin == "abs" || builtin == "sqrt" || builtin == "floor" || builtin == "ceil" || builtin == "round") {
                if (args.size() != 1) return builtinError(builtin + " expects 1 argument");
                double value = 0.0; if (!numeric(0, builtin.c_str(), value)) return std::int64_t{0};
                if (builtin == "sqrt") {
                    if (value < 0.0) return builtinError("sqrt does not accept negative values");
                    return std::sqrt(value);
                }
                if (builtin == "abs") {
                    if (std::holds_alternative<std::int64_t>(args[0])) {
                        const auto integer = std::get<std::int64_t>(args[0]);
                        if (integer == std::numeric_limits<std::int64_t>::min()) return builtinError("abs result overflows the 64-bit integer range");
                        return integer < 0 ? -integer : integer;
                    }
                    return std::fabs(value);
                }
                const double rounded = builtin == "floor" ? std::floor(value) :
                    builtin == "ceil" ? std::ceil(value) : std::round(value);
                if (!std::isfinite(rounded) || rounded < -9223372036854775808.0 || rounded >= 9223372036854775808.0)
                    return builtinError(builtin + " result is outside the 64-bit integer range");
                return static_cast<std::int64_t>(rounded);
            }
            if (builtin == "pow" || builtin == "min" || builtin == "max") {
                if (args.size() != 2) return builtinError(builtin + " expects 2 arguments");
                double a = 0.0, b = 0.0;
                if (!numeric(0, builtin.c_str(), a) || !numeric(1, builtin.c_str(), b)) return std::int64_t{0};
                if (builtin == "pow") return std::pow(a, b);
                if (builtin == "min") return std::min(a, b);
                return std::max(a, b);
            }
            if (builtin == "array") { if(!args.empty()) return builtinError("array expects no arguments"); return std::make_shared<ArrayObject>(); }
            if (builtin == "clear" || builtin == "push" || builtin == "pop" || builtin == "get" || builtin == "set" || builtin == "remove" || builtin == "has" || builtin == "has_index" || builtin == "insert" || builtin == "array_reserve" || builtin == "array_capacity" || builtin == "array_shrink_to_fit") {
                const std::size_t expected=(builtin=="pop"||builtin=="clear"||builtin=="array_capacity"||builtin=="array_shrink_to_fit")?1:((builtin=="set"||builtin=="insert")?3:2);
                if(args.size()!=expected||args.empty()||!std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) return builtinError(builtin+" expects an array and the required arguments");
                auto a=std::get<std::shared_ptr<ArrayObject>>(args[0]);
                if(builtin=="array_capacity") return static_cast<std::int64_t>(a->values.capacity());
                if(builtin=="array_shrink_to_fit") {
                    try { a->values.shrink_to_fit(); }
                    catch (const std::bad_alloc&) { return builtinError("array_shrink_to_fit could not allocate memory"); }
                    return static_cast<std::int64_t>(a->values.capacity());
                }
                if(builtin=="array_reserve") {
                    if (!isNumeric(args[1])) return builtinError("array_reserve expects a numeric capacity");
                    const double requested = toNumber(args[1], name);
                    if (!std::isfinite(requested) || requested < 0 || requested > 1000000 || std::floor(requested) != requested)
                        return builtinError("array_reserve capacity must be an integer in range 0..1000000");
                    try { a->values.reserve(static_cast<std::size_t>(requested)); }
                    catch (const std::bad_alloc&) { return builtinError("array_reserve could not allocate memory"); }
                    catch (const std::length_error&) { return builtinError("array_reserve capacity is too large"); }
                    return static_cast<std::int64_t>(a->values.capacity());
                }
                if(builtin=="clear"){const auto old=a->values.size();a->values.clear();return static_cast<std::int64_t>(old);}
                if(builtin=="push"){
                    if (wouldCreateContainerCycle(args[1], a.get())) return builtinError("array push would create a reference cycle");
                    a->values.push_back(args[1]);return static_cast<std::int64_t>(a->values.size());
                }
                if(builtin=="pop"){if(a->values.empty())return builtinError("cannot pop an empty array");auto v=a->values.back();a->values.pop_back();return v;}
                const auto parsedIndex = exactInt64(args[1]);
                if (!parsedIndex) return builtinError(builtin + " expects a finite integer index");
                auto idx=*parsedIndex;
                if(builtin=="has" || builtin=="has_index")return idx>=0&&static_cast<std::size_t>(idx)<a->values.size();
                if(builtin=="insert") {
                    if(idx<0||static_cast<std::size_t>(idx)>a->values.size())return builtinError("array insertion index out of bounds");
                    if (wouldCreateContainerCycle(args[2], a.get())) return builtinError("array insert would create a reference cycle");
                    a->values.insert(a->values.begin()+idx,args[2]);return static_cast<std::int64_t>(a->values.size());
                }
                if(idx<0||static_cast<std::size_t>(idx)>=a->values.size())return builtinError("array index out of bounds");
                if(builtin=="get")return a->values[static_cast<std::size_t>(idx)];
                if(builtin=="remove"){auto v=a->values[static_cast<std::size_t>(idx)];a->values.erase(a->values.begin()+idx);return v;}
                if (wouldCreateContainerCycle(args[2], a.get())) return builtinError("array set would create a reference cycle");
                a->values[static_cast<std::size_t>(idx)]=args[2];return true;
            }
            if (builtin == "len" || builtin == "upper" || builtin == "lower" || builtin == "to_string" || builtin == "to_int" || builtin == "to_float") {
                if (args.size() != 1) return builtinError(builtin + " expects 1 argument");
                if (builtin == "len") {
                    if(std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) return static_cast<std::int64_t>(std::get<std::shared_ptr<ArrayObject>>(args[0])->values.size());
                    std::string value; if (!stringArg(0, "len", value)) return std::int64_t{0};
                    return static_cast<std::int64_t>(utf8Offsets(value).size() - 1);
                }
                if (builtin == "upper" || builtin == "lower") {
                    std::string value; if (!stringArg(0, builtin.c_str(), value)) return std::int64_t{0};
                    return unicodeCase(value, builtin == "upper");
                }
                if (builtin == "to_string") return valueToString(args[0]);
                if (builtin == "to_int" || builtin == "to_float") {
                    if (isNumeric(args[0])) {
                        const double value = toNumber(args[0], name);
                        if (builtin == "to_int") {
                            if (!std::isfinite(value) || value < -9223372036854775808.0 || value >= 9223372036854775808.0)
                                return builtinError("to_int value is outside the supported 64-bit integer range");
                            return static_cast<std::int64_t>(value);
                        }
                        return value;
                    }
                    if (!std::holds_alternative<std::string>(args[0])) return builtinError(builtin + " expects a number or numeric string");
                    try {
                        const auto& text = std::get<std::string>(args[0]);
                        std::size_t used = 0;
                        if (builtin == "to_int") {
                            const auto value = std::stoll(text, &used);
                            if (used != text.size()) return builtinError("to_int received an invalid numeric string");
                            return static_cast<std::int64_t>(value);
                        }
                        const auto value = std::stod(text, &used);
                        if (used != text.size()) return builtinError("to_float received an invalid numeric string");
                        return value;
                    } catch (...) { return builtinError("conversion failed in " + builtin); }
                }
            }
            if (builtin == "contains" || builtin == "starts_with" || builtin == "ends_with") {
                if (args.size() != 2) return builtinError(builtin + " expects 2 arguments");
                if (builtin == "contains" && std::holds_alternative<std::shared_ptr<ArrayObject>>(args[0])) {
                    const auto& values=std::get<std::shared_ptr<ArrayObject>>(args[0])->values;
                    for (const auto& value : values) {
                        if (value == args[1] || (isNumeric(value) && isNumeric(args[1]) && toNumber(value,name)==toNumber(args[1],name))) return true;
                    }
                    return false;
                }
                std::string a, b;
                if (!stringArg(0, builtin.c_str(), a) || !stringArg(1, builtin.c_str(), b)) return false;
                if (builtin == "contains") return a.find(b) != std::string::npos;
                if (builtin == "starts_with") return a.rfind(b, 0) == 0;
                return a.size() >= b.size() && a.compare(a.size() - b.size(), b.size(), b) == 0;
            }
            if (builtin == "count") {
                if (args.size() != 2 || !std::holds_alternative<std::string>(args[0]) || !std::holds_alternative<std::string>(args[1])) return builtinError("count expects 2 string arguments");
                const auto& text = std::get<std::string>(args[0]); const auto& needle = std::get<std::string>(args[1]);
                if (needle.empty()) return static_cast<std::int64_t>(0);
                std::int64_t total = 0; std::size_t pos = 0;
                while ((pos = text.find(needle, pos)) != std::string::npos) { ++total; pos += needle.size(); }
                return total;
            }
            if (builtin == "pad_left" || builtin == "pad_right") {
                if (args.size() != 3 || !std::holds_alternative<std::string>(args[0]) || !isNumeric(args[1]) || !std::holds_alternative<std::string>(args[2])) return builtinError(builtin + " expects text, width, and fill string");
                const auto requestedWidth = exactInt64(args[1]);
                if (!requestedWidth || *requestedWidth < 0 || *requestedWidth > 100000) return builtinError(builtin + " width must be an integer in range 0..100000");
                std::string text = std::get<std::string>(args[0]); const auto width = *requestedWidth;
                const auto fill = std::get<std::string>(args[2]); if (fill.empty()) return builtinError(builtin + " fill string cannot be empty");
                const auto textLength = utf8Offsets(text).size() - 1;
                const auto fillOffsets = utf8Offsets(fill);
                if (textLength < static_cast<std::size_t>(width)) {
                    const auto n = static_cast<std::size_t>(width) - textLength;
                    std::string padding; padding.reserve(n);
                    const auto fillLength = fillOffsets.size() - 1;
                    for (std::size_t i = 0; i < n; ++i) padding.append(fill, fillOffsets[i % fillLength], fillOffsets[(i % fillLength) + 1] - fillOffsets[i % fillLength]);
                    if (builtin == "pad_left") text = padding + text; else text += padding;
                }
                return text;
            }
            if (builtin == "replace") {
                if (args.size() != 3) return builtinError("replace expects 3 arguments");
                std::string value, from, to;
                if (!stringArg(0, "replace", value) || !stringArg(1, "replace", from) || !stringArg(2, "replace", to)) return std::string{};
                if (from.empty()) return value;
                std::size_t position = 0;
                while ((position = value.find(from, position)) != std::string::npos) {
                    value.replace(position, from.size(), to);
                    position += to.size();
                }
                return value;
            }
            if (builtin == "random_int") {
                if (args.size() != 2) return builtinError("random_int expects 2 arguments");
                double low = 0.0, high = 0.0;
                if (!numeric(0, "random_int", low) || !numeric(1, "random_int", high)) return std::int64_t{0};
                const auto loValue = exactInt64(args[0]);
                const auto hiValue = exactInt64(args[1]);
                if (!loValue || !hiValue) return builtinError("random_int bounds must be finite integers");
                const auto lo = *loValue, hi = *hiValue;
                if (lo > hi) return builtinError("random_int minimum must not exceed maximum");
                static std::mt19937_64 generator{std::random_device{}()};
                return std::uniform_int_distribution<std::int64_t>(lo, hi)(generator);
            }
            if (builtin == "clock_ms") {
                if (!args.empty()) return builtinError("clock_ms expects no arguments");
                const auto now = std::chrono::steady_clock::now().time_since_epoch();
                return static_cast<std::int64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
            }

            const auto graphicsError = [&](const std::string& message) {
                runtimeError(name, message);
                return RuntimeValue{std::int64_t{0}};
            };
            const auto numberArg = [&](std::size_t index, const char* functionName) -> std::int64_t {
                if (index >= args.size()) {
                    runtimeError(name, std::string(functionName) + " expects integer arguments");
                    return 0;
                }
                const auto value = exactInt32(args[index]);
                if (!value) {
                    runtimeError(name, std::string(functionName) + " expects finite 32-bit integer arguments");
                    return 0;
                }
                return *value;
            };
            // ORBIT ASSET ENGINE 0.1 — CPU-side reusable mesh assets and instances.
            if (builtin.rfind("og3d_asset.", 0) == 0) {
                const std::string method = builtin.substr(11);
                std::string error;
                const auto failAsset = [&](const std::string& message) -> RuntimeValue { runtimeError(name, message); return std::int64_t{0}; };
                const auto idArg = [&](std::size_t i) -> std::int64_t {
                    if (i >= args.size()) { runtimeError(name, "asset handle and index arguments must be integers"); return 0; }
                    const auto value = exactInt64(args[i]);
                    if (!value) { runtimeError(name, "asset handle and index arguments must be finite integers"); return 0; }
                    return *value;
                };
                const auto colorArg = [&](std::size_t i) -> int {
                    if (i >= args.size()) { runtimeError(name, "asset color channels must be integers in range 0..255"); return -1; }
                    const auto value = exactInt32(args[i]);
                    if (!value || *value < 0 || *value > 255) { runtimeError(name, "asset color channels must be integers in range 0..255"); return -1; }
                    return *value;
                };
                const auto numArg = [&](std::size_t i) -> double { if(i>=args.size()||!isNumeric(args[i])){runtimeError(name,"asset coordinates must be numeric");return 0.0;}return toNumber(args[i],name); };
                const auto strArg = [&](std::size_t i) -> const std::string* { return i<args.size()?std::get_if<std::string>(&args[i]):nullptr; };
                if(method=="Create"){if(!args.empty())return failAsset("og3d_asset.Create expects no arguments");return assetEngine_.create();}
                if(method=="Clone"){if(args.size()!=1)return failAsset("og3d_asset.Clone expects an asset");auto copy=assetEngine_.clone(idArg(0),error);if(!copy)return failAsset(error);return copy;}
                if(method=="Clear"){if(args.size()!=1)return failAsset("og3d_asset.Clear expects an asset");if(!assetEngine_.clear(idArg(0),error))return failAsset(error);return std::int64_t{0};}
                if(method=="SetVertex"){if(args.size()!=5)return failAsset("og3d_asset.SetVertex expects asset, index, x, y, z");if(!assetEngine_.setVertex(idArg(0),idArg(1),numArg(2),numArg(3),numArg(4),error))return failAsset(error);return std::int64_t{0};}
                if(method=="VertexCount"){if(args.size()!=1)return failAsset("og3d_asset.VertexCount expects an asset");return static_cast<std::int64_t>(assetEngine_.vertexCount(idArg(0)));}
                if(method=="TriangleCount"){if(args.size()!=1)return failAsset("og3d_asset.TriangleCount expects an asset");return static_cast<std::int64_t>(assetEngine_.triangleCount(idArg(0)));}
                if(method=="Load"){if(args.size()!=1||!strArg(0))return failAsset("og3d_asset.Load expects a file path");auto id=assetEngine_.load(*strArg(0),error);if(!id)return failAsset(error);return id;}
                if(method=="Validate"){if(args.size()!=1||!strArg(0))return failAsset("og3d_asset.Validate expects a file path");if(!assetEngine_.validate(*strArg(0),error))return failAsset(error);return true;}
                if(method=="Save"){if(args.size()!=2||!strArg(1))return failAsset("og3d_asset.Save expects asset and file path");if(!assetEngine_.save(idArg(0),*strArg(1),error))return failAsset(error);return true;}
                if(method=="AddVertex"){if(args.size()!=4)return failAsset("og3d_asset.AddVertex expects asset, x, y, z");if(!assetEngine_.addVertex(idArg(0),numArg(1),numArg(2),numArg(3),error))return failAsset(error);return std::int64_t{0};}
                if(method=="AddTriangle"){if(args.size()!=4)return failAsset("og3d_asset.AddTriangle expects asset, vertex_a, vertex_b, vertex_c");if(!assetEngine_.addTriangle(idArg(0),idArg(1),idArg(2),idArg(3),error))return failAsset(error);return std::int64_t{0};}
                if(method=="SetColor"){
                    if(args.size()!=4)return failAsset("og3d_asset.SetColor expects asset, red, green, blue");
                    const int red=colorArg(1), green=colorArg(2), blue=colorArg(3);
                    if (diagnostics_.hasErrors()) return std::int64_t{0};
                    if(!assetEngine_.setColor(idArg(0),red,green,blue,error))return failAsset(error);
                    return std::int64_t{0};
                }
                if(method=="SetName"){if(args.size()!=2||!strArg(1))return failAsset("og3d_asset.SetName expects asset and name");if(!assetEngine_.setName(idArg(0),*strArg(1),error))return failAsset(error);return std::int64_t{0};}
                if(method=="Spawn"){if(args.size()!=4)return failAsset("og3d_asset.Spawn expects asset, x, y, z");auto id=assetEngine_.spawn(idArg(0),numArg(1),numArg(2),numArg(3),error);if(!id)return failAsset(error);return id;}
                if(method=="SetPosition"||method=="SetRotation"||method=="SetScale") {if(args.size()!=4)return failAsset("og3d_asset transform expects instance, x, y, z");bool ok=method=="SetPosition"?assetEngine_.setPosition(idArg(0),numArg(1),numArg(2),numArg(3),error):method=="SetRotation"?assetEngine_.setRotation(idArg(0),numArg(1),numArg(2),numArg(3),error):assetEngine_.setScale(idArg(0),numArg(1),numArg(2),numArg(3),error);if(!ok)return failAsset(error);return std::int64_t{0};}
                if(method=="SetVisible"){if(args.size()!=2||!std::holds_alternative<bool>(args[1]))return failAsset("og3d_asset.SetVisible expects instance and bool");if(!assetEngine_.setVisible(idArg(0),std::get<bool>(args[1]),error))return failAsset(error);return std::int64_t{0};}
                if(method=="Remove"){if(args.size()!=1)return failAsset("og3d_asset.Remove expects an instance");if(!assetEngine_.remove(idArg(0),error))return failAsset(error);return std::int64_t{0};}
                if(method=="Unload"){if(args.size()!=1)return failAsset("og3d_asset.Unload expects an asset");if(!assetEngine_.unload(idArg(0),error))return failAsset(error);return std::int64_t{0};}
                if(method=="AssetCount"){if(!args.empty())return failAsset("og3d_asset.AssetCount expects no arguments");return static_cast<std::int64_t>(assetEngine_.assetCount());}
                if(method=="InstanceCount"){if(!args.empty())return failAsset("og3d_asset.InstanceCount expects no arguments");return static_cast<std::int64_t>(assetEngine_.instanceCount());}
                if(method=="Draw"){
                    if(args.size()!=2)return failAsset("og3d_asset.Draw expects window and instance");
                    const auto* instance=assetEngine_.getInstance(idArg(1));if(!instance)return failAsset("unknown instance handle");if(!instance->visible)return std::int64_t{0};
                    const auto* asset=assetEngine_.getAsset(instance->asset);if(!asset)return failAsset("instance asset is unavailable");
                    const double rx=instance->rx*3.141592653589793/180.0, ry=instance->ry*3.141592653589793/180.0, rz=instance->rz*3.141592653589793/180.0;
                    const double cx=std::cos(rx),sx=std::sin(rx),cy=std::cos(ry),sy=std::sin(ry),cz=std::cos(rz),sz=std::sin(rz);
                    auto transform=[&](const AssetVertex& v){double x=v.x*instance->sx,y=v.y*instance->sy,z=v.z*instance->sz;double y1=y*cx-z*sx,z1=y*sx+z*cx;double x2=x*cy+z1*sy,z2=-x*sy+z1*cy;return AssetVertex{x2*cz-y1*sz+instance->x,x2*sz+y1*cz+instance->y,z2+instance->z};};
                    for(const auto& tri:asset->triangles){auto a=transform(asset->vertices[tri.a]),b=transform(asset->vertices[tri.b]),c=transform(asset->vertices[tri.c]);if(!graphics_.triangle3D(idArg(0),a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z,asset->red,asset->green,asset->blue,error))return failAsset(error);}
                    return std::int64_t{0};
                }
                return failAsset("unknown og3d_asset method '"+method+"'");
            }

            // ORBIT APP ENGINE 0.2 namespaced window API.
            if (builtin.rfind("og_window.", 0) == 0) {
                const std::string method = builtin.substr(10);
                std::string error;
                const auto windowId = [&](std::size_t index) -> std::int64_t {
                    if (index >= args.size()) {
                        runtimeError(name, "og_window method expects an integer window handle");
                        return 0;
                    }
                    const auto value = exactInt64(args[index]);
                    if (!value) { runtimeError(name, "og_window method expects a finite integer window handle"); return 0; }
                    return *value;
                };
                const auto intArg = [&](std::size_t index) -> int {
                    if (index >= args.size()) { runtimeError(name, "og_window method expects integer arguments"); return 0; }
                    const auto value = exactInt32(args[index]);
                    if (!value) { runtimeError(name, "og_window method expects finite 32-bit integer arguments"); return 0; }
                    return *value;
                };
                const auto fail = [&](const std::string& message) -> RuntimeValue {
                    runtimeError(name, message);
                    return std::int64_t{0};
                };
                if (method == "create") {
                    if (args.size() != 3 || !std::holds_alternative<std::string>(args[0]))
                        return fail("og_window.create expects title, width, height");
                    const auto id = graphics_.createWindow(std::get<std::string>(args[0]), intArg(1), intArg(2), error);
                    if (!id) return fail(error);
                    return id;
                }
                if (method == "clear") {
                    if (args.size() != 4) return fail("og_window.clear expects window, red, green, blue");
                    if (!graphics_.clear(windowId(0), intArg(1), intArg(2), intArg(3), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "rect") {
                    if (args.size() != 8) return fail("og_window.rect expects window, x, y, width, height, red, green, blue");
                    if (!graphics_.rectangle(windowId(0), intArg(1), intArg(2), intArg(3), intArg(4), intArg(5), intArg(6), intArg(7), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "text") {
                    if (args.size() != 7 || !std::holds_alternative<std::string>(args[3]))
                        return fail("og_window.text expects window, x, y, text, red, green, blue");
                    if (!graphics_.text(windowId(0), intArg(1), intArg(2), std::get<std::string>(args[3]),
                                        intArg(4), intArg(5), intArg(6), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "present") {
                    if (args.size() != 1) return fail("og_window.present expects window");
                    if (!graphics_.present(windowId(0), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "poll" || method == "is_open") {
                    if (args.size() != 1) return fail("og_window.poll expects window");
                    bool open = false;
                    if (!graphics_.poll(windowId(0), open, error)) return fail(error);
                    return open;
                }
                if (method == "close") {
                    if (args.size() != 1) return fail("og_window.close expects window");
                    if (!graphics_.close(windowId(0), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "set_title") {
                    if (args.size() != 2 || !std::holds_alternative<std::string>(args[1])) return fail("og_window.set_title expects window and title");
                    if (!graphics_.setTitle(windowId(0), std::get<std::string>(args[1]), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "set_size") {
                    if (args.size() != 3) return fail("og_window.set_size expects window, width, height");
                    if (!graphics_.setSize(windowId(0), intArg(1), intArg(2), error)) return fail(error);
                    return std::int64_t{0};
                }
                if (method == "delay") {
                    if (args.size() != 1) return fail("og_window.delay expects milliseconds");
                    graphics_.delay(intArg(0));
                    return std::int64_t{0};
                }
                return fail("unknown og_window method '" + method + "'");
            }

            // ORBIT INPUT 0.2 — keyboard, mouse, and event-based text input for an OG window.
            if (builtin.rfind("og_input.", 0) == 0) {
                const std::string method = builtin.substr(9);
                const auto failInput = [&](const std::string& message) -> RuntimeValue {
                    runtimeError(name, message);
                    return std::int64_t{0};
                };
                if (args.empty()) return failInput("og_input methods expect an integer window handle first");
                const auto parsedId = exactInt64(args[0]);
                if (!parsedId) return failInput("og_input methods expect a finite integer window handle first");
                const auto id = *parsedId;
                std::string error;
                bool state = false;
                if (method == "text_input") {
                    if (args.size() != 1) return failInput("og_input.text_input expects window");
                    std::string text;
                    if (!graphics_.takeTextInput(id, text, error)) return failInput(error);
                    return text;
                }
                if (method == "key_down" || method == "key_pressed") {
                    if (args.size() != 2 || !std::holds_alternative<std::string>(args[1])) return failInput("og_input." + method + " expects window and key name string");
                    const auto& key = std::get<std::string>(args[1]);
                    const bool ok = method == "key_down" ? graphics_.keyDown(id, key, state, error) : graphics_.keyPressed(id, key, state, error);
                    if (!ok) return failInput(error);
                    return state;
                }
                if (method == "mouse_x" || method == "mouse_y") {
                    if (args.size() != 1) return failInput("og_input." + method + " expects window");
                    int x = 0, y = 0;
                    if (!graphics_.mousePosition(id, x, y, error)) return failInput(error);
                    return static_cast<std::int64_t>(method == "mouse_x" ? x : y);
                }
                if (method == "mouse_down" || method == "mouse_pressed") {
                    if (args.size() != 2) return failInput("og_input." + method + " expects window and mouse button number (1=left, 2=middle, 3=right)");
                    const auto parsedButton = exactInt32(args[1]);
                    if (!parsedButton) return failInput("mouse button must be a finite 32-bit integer");
                    const int button = *parsedButton;
                    const bool ok = method == "mouse_down" ? graphics_.mouseDown(id, button, state, error) : graphics_.mousePressed(id, button, state, error);
                    if (!ok) return failInput(error);
                    return state;
                }
                return failInput("unknown og_input method '" + method + "'");
            }

            // ORBIT GRAPHICS 3D 0.2 — depth-buffered primitives and renderer controls.
            if (builtin.rfind("og3d.", 0) == 0) {
                const std::string method = builtin.substr(5);
                std::string error;
                const auto fail3D = [&](const std::string& message) -> RuntimeValue {
                    runtimeError(name, message);
                    return std::int64_t{0};
                };
                const auto id3D = [&]() -> std::int64_t {
                    if (args.empty()) { runtimeError(name, "og3d method expects an integer window handle as its first argument"); return 0; }
                    const auto value = exactInt64(args[0]);
                    if (!value) { runtimeError(name, "og3d method expects a finite integer window handle as its first argument"); return 0; }
                    return *value;
                };
                const auto num3D = [&](std::size_t index) -> double {
                    if (index >= args.size() || !isNumeric(args[index])) {
                        runtimeError(name, "og3d method expects numeric arguments");
                        return 0.0;
                    }
                    return toNumber(args[index], name);
                };
                const auto int3D = [&](std::size_t index) -> int {
                    if (index >= args.size()) { runtimeError(name, "og3d color channels must be integers"); return 0; }
                    const auto value = exactInt32(args[index]);
                    if (!value) { runtimeError(name, "og3d color channels must be finite 32-bit integers"); return 0; }
                    return *value;
                };
                if (method == "camera") {
                    if (args.size() != 7) return fail3D("og3d.camera expects window, x, y, z, yaw, pitch, fov");
                    if (!graphics_.setCamera3D(id3D(), num3D(1), num3D(2), num3D(3),
                                               num3D(4), num3D(5), num3D(6), error)) return fail3D(error);
                    return std::int64_t{0};
                }
                if (method == "line") {
                    if (args.size() != 10) return fail3D("og3d.line expects window, x1, y1, z1, x2, y2, z2, red, green, blue");
                    if (!graphics_.line3D(id3D(), num3D(1), num3D(2), num3D(3),
                                          num3D(4), num3D(5), num3D(6),
                                          int3D(7), int3D(8), int3D(9), error)) return fail3D(error);
                    return std::int64_t{0};
                }
                if (method == "cube" || method == "solid_cube") {
                    if (args.size() != 8) return fail3D("og3d." + method + " expects window, x, y, z, size, red, green, blue");
                    const bool ok = method == "cube"
                        ? graphics_.cube3D(id3D(), num3D(1), num3D(2), num3D(3), num3D(4), int3D(5), int3D(6), int3D(7), error)
                        : graphics_.solidCube3D(id3D(), num3D(1), num3D(2), num3D(3), num3D(4), int3D(5), int3D(6), int3D(7), error);
                    if (!ok) return fail3D(error);
                    return std::int64_t{0};
                }
                if (method == "triangle") {
                    if (args.size() != 13) return fail3D("og3d.triangle expects window, x1, y1, z1, x2, y2, z2, x3, y3, z3, red, green, blue");
                    if (!graphics_.triangle3D(id3D(), num3D(1), num3D(2), num3D(3),
                                              num3D(4), num3D(5), num3D(6),
                                              num3D(7), num3D(8), num3D(9),
                                              int3D(10), int3D(11), int3D(12), error)) return fail3D(error);
                    return std::int64_t{0};
                }
                if (method == "set_render_distance") {
                    if (args.size()!=2) return fail3D("og3d.set_render_distance expects window and distance");
                    if (!graphics_.setRenderDistance3D(id3D(),num3D(1),error)) return fail3D(error);
                    return std::int64_t{0};
                }
                if (method == "set_wireframe" || method == "set_vsync") {
                    if (args.size()!=2 || !std::holds_alternative<bool>(args[1])) return fail3D("og3d."+method+" expects window and bool");
                    const bool enabled=std::get<bool>(args[1]);
                    const bool ok=method=="set_wireframe" ? graphics_.setWireframe3D(id3D(),enabled,error) : graphics_.setVsync3D(id3D(),enabled,error);
                    if (!ok) return fail3D(error);
                    return std::int64_t{0};
                }
                if (method == "set_fps_limit") {
                    if (args.size()!=2) return fail3D("og3d.set_fps_limit expects window and FPS (0=unlimited)");
                    if (!graphics_.setFpsLimit3D(id3D(),int3D(1),error)) return fail3D(error);
                    return std::int64_t{0};
                }
                return fail3D("unknown og3d method '" + method + "'");
            }

            // ORBIT GRAPHICS 0.2 built-ins.
            const auto ogInt = [&](std::size_t index, const char* functionName) -> int {
                return static_cast<int>(numberArg(index, functionName));
            };
            if (name.lexeme == "og_init") {
                if (args.size() != 3) return graphicsError("og_init expects 3 arguments: title, width, height");
                if (!std::holds_alternative<std::string>(args[0])) return graphicsError("og_init title must be a string");
                return og::init(std::get<std::string>(args[0]).c_str(), ogInt(1, "og_init"), ogInt(2, "og_init"));
            }
            if (name.lexeme == "og_shutdown") {
                if (!args.empty()) return graphicsError("og_shutdown expects no arguments");
                og::shutdown(); return std::int64_t{0};
            }
            if (name.lexeme == "og_is_open" || name.lexeme == "og_poll") {
                if (!args.empty()) return graphicsError(name.lexeme + " expects no arguments");
                return name.lexeme == "og_poll" ? og::poll() : og::is_open();
            }
            if (name.lexeme == "og_present") {
                if (!args.empty()) return graphicsError("og_present expects no arguments");
                og::present(); return std::int64_t{0};
            }
            if (name.lexeme == "og_delay") {
                if (args.size() != 1) return graphicsError("og_delay expects 1 argument: milliseconds");
                og::delay(static_cast<std::uint32_t>(std::clamp<std::int64_t>(numberArg(0, "og_delay"), 0, 60000)));
                return std::int64_t{0};
            }
            if (name.lexeme == "og_width" || name.lexeme == "og_height" || name.lexeme == "og_time_ms") {
                if (!args.empty()) return graphicsError(name.lexeme + " expects no arguments");
                if (name.lexeme == "og_width") return static_cast<std::int64_t>(og::width());
                if (name.lexeme == "og_height") return static_cast<std::int64_t>(og::height());
                return static_cast<std::int64_t>(og::time_ms());
            }
            if (name.lexeme == "og_last_error") {
                if (!args.empty()) return graphicsError("og_last_error expects no arguments");
                return std::string(og::last_error());
            }
            if (name.lexeme == "og_clear") {
                if (args.size() != 3) return graphicsError("og_clear expects 3 arguments: red, green, blue");
                og::clear(ogInt(0, "og_clear"), ogInt(1, "og_clear"), ogInt(2, "og_clear"));
                return std::int64_t{0};
            }
            if (name.lexeme == "og_pixel") {
                if (args.size() != 5) return graphicsError("og_pixel expects 5 arguments: x, y, red, green, blue");
                og::pixel(ogInt(0, "og_pixel"), ogInt(1, "og_pixel"), ogInt(2, "og_pixel"), ogInt(3, "og_pixel"), ogInt(4, "og_pixel"));
                return std::int64_t{0};
            }
            if (name.lexeme == "og_line") {
                if (args.size() != 7) return graphicsError("og_line expects 7 arguments: x1, y1, x2, y2, red, green, blue");
                og::line(ogInt(0, "og_line"), ogInt(1, "og_line"), ogInt(2, "og_line"), ogInt(3, "og_line"), ogInt(4, "og_line"), ogInt(5, "og_line"), ogInt(6, "og_line"));
                return std::int64_t{0};
            }
            if (name.lexeme == "og_rect") {
                if (args.size() != 7) return graphicsError("og_rect expects 7 arguments: x, y, width, height, red, green, blue");
                og::rect(ogInt(0, "og_rect"), ogInt(1, "og_rect"), ogInt(2, "og_rect"), ogInt(3, "og_rect"), ogInt(4, "og_rect"), ogInt(5, "og_rect"), ogInt(6, "og_rect"));
                return std::int64_t{0};
            }
            if (name.lexeme == "og_frame") {
                if (args.size() != 8) return graphicsError("og_frame expects 8 arguments: x, y, width, height, thickness, red, green, blue");
                og::frame(ogInt(0, "og_frame"), ogInt(1, "og_frame"), ogInt(2, "og_frame"), ogInt(3, "og_frame"), ogInt(4, "og_frame"), ogInt(5, "og_frame"), ogInt(6, "og_frame"), ogInt(7, "og_frame"));
                return std::int64_t{0};
            }
            const auto ogRGBA = [&](const std::string& fn, std::size_t count, auto call) -> RuntimeValue {
                if (args.size() != count) return graphicsError(fn + " expects " + std::to_string(count) + " arguments");
                std::vector<int> v; v.reserve(count);
                for (std::size_t i=0;i<count;++i) v.push_back(ogInt(i, fn.c_str()));
                call(v); return std::int64_t{0};
            };
            if (name.lexeme == "og_clear_rgba") return ogRGBA("og_clear_rgba",4,[](const auto&v){og::clear_rgba(v[0],v[1],v[2],v[3]);});
            if (name.lexeme == "og_pixel_rgba") return ogRGBA("og_pixel_rgba",6,[](const auto&v){og::pixel_rgba(v[0],v[1],v[2],v[3],v[4],v[5]);});
            if (name.lexeme == "og_line_rgba") return ogRGBA("og_line_rgba",8,[](const auto&v){og::line_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]);});
            if (name.lexeme == "og_rect_rgba") return ogRGBA("og_rect_rgba",8,[](const auto&v){og::rect_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]);});
            if (name.lexeme == "og_fill_rect") return ogRGBA("og_fill_rect",7,[](const auto&v){og::fill_rect(v[0],v[1],v[2],v[3],v[4],v[5],v[6]);});
            if (name.lexeme == "og_fill_rect_rgba") return ogRGBA("og_fill_rect_rgba",8,[](const auto&v){og::fill_rect_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]);});
            if (name.lexeme == "og_frame_rgba") return ogRGBA("og_frame_rgba",9,[](const auto&v){og::frame_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8]);});
            if (name.lexeme == "og_circle") return ogRGBA("og_circle",6,[](const auto&v){og::circle(v[0],v[1],v[2],v[3],v[4],v[5]);});
            if (name.lexeme == "og_circle_rgba") return ogRGBA("og_circle_rgba",7,[](const auto&v){og::circle_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6]);});
            if (name.lexeme == "og_fill_circle") return ogRGBA("og_fill_circle",6,[](const auto&v){og::fill_circle(v[0],v[1],v[2],v[3],v[4],v[5]);});
            if (name.lexeme == "og_fill_circle_rgba") return ogRGBA("og_fill_circle_rgba",7,[](const auto&v){og::fill_circle_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6]);});
            if (name.lexeme == "og_ellipse") return ogRGBA("og_ellipse",7,[](const auto&v){og::ellipse(v[0],v[1],v[2],v[3],v[4],v[5],v[6]);});
            if (name.lexeme == "og_ellipse_rgba") return ogRGBA("og_ellipse_rgba",8,[](const auto&v){og::ellipse_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]);});
            if (name.lexeme == "og_fill_ellipse") return ogRGBA("og_fill_ellipse",7,[](const auto&v){og::fill_ellipse(v[0],v[1],v[2],v[3],v[4],v[5],v[6]);});
            if (name.lexeme == "og_fill_ellipse_rgba") return ogRGBA("og_fill_ellipse_rgba",8,[](const auto&v){og::fill_ellipse_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]);});
            if (name.lexeme == "og_triangle") return ogRGBA("og_triangle",9,[](const auto&v){og::triangle(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8]);});
            if (name.lexeme == "og_triangle_rgba") return ogRGBA("og_triangle_rgba",10,[](const auto&v){og::triangle_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9]);});
            if (name.lexeme == "og_fill_triangle") return ogRGBA("og_fill_triangle",9,[](const auto&v){og::fill_triangle(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8]);});
            if (name.lexeme == "og_fill_triangle_rgba") return ogRGBA("og_fill_triangle_rgba",10,[](const auto&v){og::fill_triangle_rgba(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9]);});
            if (name.lexeme == "og_text_rgba") {
                if(args.size()!=8) return graphicsError("og_text_rgba expects 8 arguments: x, y, text, red, green, blue, alpha, scale");
                if(!std::holds_alternative<std::string>(args[2])) return graphicsError("og_text_rgba text must be a string");
                og::text_rgba(ogInt(0,"og_text_rgba"),ogInt(1,"og_text_rgba"),std::get<std::string>(args[2]).c_str(),ogInt(3,"og_text_rgba"),ogInt(4,"og_text_rgba"),ogInt(5,"og_text_rgba"),ogInt(6,"og_text_rgba"),ogInt(7,"og_text_rgba"));
                return std::int64_t{0};
            }
            if (name.lexeme == "og_text") {
                if (args.size() != 7) return graphicsError("og_text expects 7 arguments: x, y, text, red, green, blue, scale");
                if (!std::holds_alternative<std::string>(args[2])) return graphicsError("og_text text must be a string");
                og::text(ogInt(0, "og_text"), ogInt(1, "og_text"), std::get<std::string>(args[2]).c_str(), ogInt(3, "og_text"), ogInt(4, "og_text"), ogInt(5, "og_text"), ogInt(6, "og_text"));
                return std::int64_t{0};
            }

            if (name.lexeme == "gfx_window") {
                if (args.size() != 3) return graphicsError("gfx_window expects 3 arguments: title, width, height");
                if (!std::holds_alternative<std::string>(args[0])) return graphicsError("gfx_window title must be a string");
                std::string error;
                auto id = graphics_.createWindow(std::get<std::string>(args[0]),
                    static_cast<int>(numberArg(1, "gfx_window")),
                    static_cast<int>(numberArg(2, "gfx_window")), error);
                if (!error.empty()) return graphicsError(error);
                return id;
            }
            if (name.lexeme == "gfx_clear") {
                if (args.size() != 4) return graphicsError("gfx_clear expects 4 arguments: window, red, green, blue");
                std::string error;
                if (!graphics_.clear(numberArg(0,"gfx_clear"), static_cast<int>(numberArg(1,"gfx_clear")),
                    static_cast<int>(numberArg(2,"gfx_clear")), static_cast<int>(numberArg(3,"gfx_clear")), error))
                    return graphicsError(error);
                return std::int64_t{0};
            }
            if (name.lexeme == "gfx_rect") {
                if (args.size() != 8) return graphicsError("gfx_rect expects 8 arguments: window, x, y, width, height, red, green, blue");
                std::string error;
                if (!graphics_.rectangle(numberArg(0,"gfx_rect"), static_cast<int>(numberArg(1,"gfx_rect")),
                    static_cast<int>(numberArg(2,"gfx_rect")), static_cast<int>(numberArg(3,"gfx_rect")),
                    static_cast<int>(numberArg(4,"gfx_rect")), static_cast<int>(numberArg(5,"gfx_rect")),
                    static_cast<int>(numberArg(6,"gfx_rect")), static_cast<int>(numberArg(7,"gfx_rect")), error))
                    return graphicsError(error);
                return std::int64_t{0};
            }
            if (name.lexeme == "gfx_present") {
                if (args.size() != 1) return graphicsError("gfx_present expects 1 argument: window");
                std::string error;
                if (!graphics_.present(numberArg(0,"gfx_present"), error)) return graphicsError(error);
                return std::int64_t{0};
            }
            if (name.lexeme == "gfx_poll") {
                if (args.size() != 1) return graphicsError("gfx_poll expects 1 argument: window");
                std::string error; bool open = false;
                if (!graphics_.poll(numberArg(0,"gfx_poll"), open, error)) return graphicsError(error);
                return open;
            }
            if (name.lexeme == "gfx_close") {
                if (args.size() != 1) return graphicsError("gfx_close expects 1 argument: window");
                std::string error;
                if (!graphics_.close(numberArg(0,"gfx_close"), error)) return graphicsError(error);
                return std::int64_t{0};
            }
            if (name.lexeme == "gfx_delay") {
                if (args.size() != 1) return graphicsError("gfx_delay expects 1 argument: milliseconds");
                graphics_.delay(static_cast<int>(numberArg(0,"gfx_delay")));
                return std::int64_t{0};
            }

            auto fn=functions_.find(name.lexeme);
            if(fn==functions_.end()){runtimeError(name,"unknown function '"+name.lexeme+"'");return std::int64_t{0};}
            return callFunction(fn->second,args,name);
        }
        RuntimeValue value;
        if(auto* v=resolve(name.lexeme)) value=v->value;
        else {runtimeError(name,"unknown variable '"+name.lexeme+"'");return std::int64_t{0};}
        while(check(TokenKind::Dot)||check(TokenKind::LeftBracket)){
            if(match(TokenKind::Dot)){Token field=advance();if(!std::holds_alternative<std::shared_ptr<StructObject>>(value)){runtimeError(field,"field access requires a structure");return std::int64_t{0};}auto obj=std::get<std::shared_ptr<StructObject>>(value);auto it=obj->fields.find(field.lexeme);if(it==obj->fields.end()){runtimeError(field,"unknown structure field '"+field.lexeme+"'");return std::int64_t{0};}value=it->second;}
            else {advance();auto idxv=expression();consume(TokenKind::RightBracket,"expected ']' after array index");if(!std::holds_alternative<std::shared_ptr<ArrayObject>>(value)){runtimeError(name,"array index requires an array");return std::int64_t{0};}auto a=std::get<std::shared_ptr<ArrayObject>>(value);const auto parsedIndex=exactInt64(idxv);if(!parsedIndex){runtimeError(name,"array index must be a finite integer");return std::int64_t{0};}auto idx=*parsedIndex;if(idx<0||static_cast<std::size_t>(idx)>=a->values.size()){runtimeError(name,"array index out of bounds");return std::int64_t{0};}value=a->values[static_cast<std::size_t>(idx)];}
        }
        return value;
    }
    runtimeError(peek(),"expected an expression");if(!atEnd())advance();return std::int64_t{0};
}
RuntimeValue Interpreter::applyBinary(const Token& op,RuntimeValue l,RuntimeValue r){
    if(op.kind==TokenKind::Plus&&(std::holds_alternative<std::string>(l)||std::holds_alternative<std::string>(r)))return valueToString(l)+valueToString(r);
    if(!isNumeric(l)||!isNumeric(r)){runtimeError(op,"operator requires numeric values");return std::int64_t{0};}
    bool ints=std::holds_alternative<std::int64_t>(l)&&std::holds_alternative<std::int64_t>(r);double a=toNumber(l,op),b=toNumber(r,op);
    if((op.kind==TokenKind::Slash||op.kind==TokenKind::Percent)&&b==0){runtimeError(op,"division by zero");return std::int64_t{0};}
    if(ints){
        const auto x=std::get<std::int64_t>(l), y=std::get<std::int64_t>(r);
        constexpr auto minValue=std::numeric_limits<std::int64_t>::min();
        constexpr auto maxValue=std::numeric_limits<std::int64_t>::max();
        const auto overflow=[&](){runtimeError(op,"integer arithmetic overflow");return RuntimeValue{std::int64_t{0}};};
        switch(op.kind){
            case TokenKind::Plus:
                if ((y>0 && x>maxValue-y) || (y<0 && x<minValue-y)) return overflow();
                return x+y;
            case TokenKind::Minus:
                if ((y<0 && x>maxValue+y) || (y>0 && x<minValue+y)) return overflow();
                return x-y;
            case TokenKind::Star:
                if (x!=0 && y!=0) {
                    if ((x==-1 && y==minValue) || (y==-1 && x==minValue)) return overflow();
                    if (x>0) {
                        if ((y>0 && x>maxValue/y) || (y<0 && y<minValue/x)) return overflow();
                    } else {
                        if ((y>0 && x<minValue/y) || (y<0 && x<maxValue/y)) return overflow();
                    }
                }
                return x*y;
            case TokenKind::Slash:
                if (x==minValue && y==-1) return overflow();
                return x/y;
            case TokenKind::Percent:
                if (x==minValue && y==-1) return overflow();
                return x%y;
            default:break;
        }
    }
    switch(op.kind){case TokenKind::Plus:return a+b;case TokenKind::Minus:return a-b;case TokenKind::Star:return a*b;case TokenKind::Slash:return a/b;case TokenKind::Percent:return std::fmod(a,b);default:break;}return std::int64_t{0};
}
std::string Interpreter::valueToString(const RuntimeValue& v) const {
    if(std::holds_alternative<std::string>(v))return std::get<std::string>(v);
    if(std::holds_alternative<bool>(v))return std::get<bool>(v)?"true":"false";
    if(std::holds_alternative<std::int64_t>(v))return std::to_string(std::get<std::int64_t>(v));
    if(std::holds_alternative<double>(v)){std::ostringstream o;o<<std::setprecision(15)<<std::get<double>(v);return o.str();}
    if(std::holds_alternative<std::shared_ptr<ArrayObject>>(v)){auto a=std::get<std::shared_ptr<ArrayObject>>(v);std::string out="[";for(std::size_t i=0;i<a->values.size();++i){if(i)out+=", ";out+=valueToString(a->values[i]);}return out+"]";}
    if(std::holds_alternative<std::shared_ptr<StructObject>>(v)){auto o=std::get<std::shared_ptr<StructObject>>(v);std::vector<std::string> keys;keys.reserve(o->fields.size());for(const auto& f:o->fields)keys.push_back(f.first);std::sort(keys.begin(),keys.end());std::string out=o->type+"{";bool first=true;for(const auto& key:keys){if(!first)out+=", ";first=false;out+=key+": "+valueToString(o->fields.at(key));}return out+"}";}
    const auto& e=std::get<EnumValue>(v);return e.type+"."+e.variant;
}
bool Interpreter::truthy(const RuntimeValue& v) const {
    if(std::holds_alternative<bool>(v))return std::get<bool>(v);
    if(std::holds_alternative<std::int64_t>(v))return std::get<std::int64_t>(v)!=0;
    if(std::holds_alternative<double>(v))return std::get<double>(v)!=0.0;
    if(std::holds_alternative<std::string>(v))return !std::get<std::string>(v).empty();
    if(std::holds_alternative<std::shared_ptr<ArrayObject>>(v))return !std::get<std::shared_ptr<ArrayObject>>(v)->values.empty();
    return true;
}
bool Interpreter::valueMatchesType(const std::string& type,const RuntimeValue& value) const {
    if(type.empty()||type=="any")return true;
    if(type=="int")return std::holds_alternative<std::int64_t>(value);
    if(type=="float")return isNumeric(value);
    if(type=="bool")return std::holds_alternative<bool>(value);
    if(type=="string")return std::holds_alternative<std::string>(value);
    if(type=="array")return std::holds_alternative<std::shared_ptr<ArrayObject>>(value);
    if(structTypes_.contains(type))return std::holds_alternative<std::shared_ptr<StructObject>>(value)&&std::get<std::shared_ptr<StructObject>>(value)->type==type;
    if(enumTypes_.contains(type))return std::holds_alternative<EnumValue>(value)&&std::get<EnumValue>(value).type==type;
    return true;
}
bool Interpreter::isNumeric(const RuntimeValue& v)const{return std::holds_alternative<std::int64_t>(v)||std::holds_alternative<double>(v);}
double Interpreter::toNumber(const RuntimeValue& v,const Token&) {if(std::holds_alternative<std::int64_t>(v))return static_cast<double>(std::get<std::int64_t>(v));if(std::holds_alternative<double>(v))return std::get<double>(v);return 0;}
Interpreter::Variable* Interpreter::resolve(const std::string& n){for(auto s=scopes_.rbegin();s!=scopes_.rend();++s){auto i=s->find(n);if(i!=s->end())return &i->second;}return nullptr;}
std::int64_t Interpreter::elapsedMilliseconds() const {
    if (runStarted_.time_since_epoch().count() == 0) return 0;
    const auto elapsed = std::chrono::steady_clock::now() - runStarted_;
    return static_cast<std::int64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
}

void Interpreter::resetProfiler() {
    statementsExecuted_ = 0;
    functionCalls_ = 0;
    loopIterations_ = 0;
    maxCallDepth_ = callDepth_;
    runStarted_ = std::chrono::steady_clock::now();
}

std::size_t Interpreter::estimatedRuntimeMemoryBytes() const {
    std::unordered_set<const ArrayObject*> seenArrays;
    std::unordered_set<const StructObject*> seenStructs;
    std::function<std::size_t(const RuntimeValue&)> estimateValue;
    estimateValue = [&](const RuntimeValue& value) -> std::size_t {
        if (const auto* text = std::get_if<std::string>(&value)) return text->capacity();
        if (const auto* array = std::get_if<std::shared_ptr<ArrayObject>>(&value)) {
            if (!*array || !seenArrays.insert(array->get()).second) return 0;
            std::size_t bytes = sizeof(ArrayObject) + (*array)->values.capacity() * sizeof(RuntimeValue);
            for (const auto& item : (*array)->values) bytes += estimateValue(item);
            return bytes;
        }
        if (const auto* object = std::get_if<std::shared_ptr<StructObject>>(&value)) {
            if (!*object || !seenStructs.insert(object->get()).second) return 0;
            std::size_t bytes = sizeof(StructObject) + (*object)->fields.bucket_count() * sizeof(void*);
            bytes += (*object)->type.capacity();
            for (const auto& [key, item] : (*object)->fields)
                bytes += sizeof(RuntimeValue) + key.capacity() + estimateValue(item);
            return bytes;
        }
        return 0;
    };

    std::size_t bytes = scopes_.capacity() * sizeof(decltype(scopes_)::value_type);
    for (const auto& scope : scopes_) {
        bytes += scope.bucket_count() * sizeof(void*);
        for (const auto& [name, variable] : scope)
            bytes += sizeof(Variable) + name.capacity() + estimateValue(variable.value);
    }
    return bytes;
}

void Interpreter::runtimeError(const Token& t,const std::string& m){diagnostics_.report(t.location,m);}
void Interpreter::synchronize(){while(!atEnd()&&!check(TokenKind::Semicolon)&&!check(TokenKind::RightBrace))advance();if(check(TokenKind::Semicolon))advance();}
}
