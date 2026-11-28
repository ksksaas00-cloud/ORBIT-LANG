#pragma once
#include "orbit/diagnostic.hpp"
#include "orbit/token.hpp"
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <vector>

namespace orbit {
class SemanticAnalyzer {
public:
    SemanticAnalyzer(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics);
    bool analyze();
private:
    struct Symbol { std::string type; bool mutableValue{false}; SourceLocation location; std::string elementType; };
    struct FunctionSymbol { std::vector<std::string> parameterTypes; std::string returnType{"void"}; SourceLocation location; };
    const std::vector<Token>& tokens_;
    DiagnosticEngine& diagnostics_;
    std::size_t current_{0};
    std::vector<std::unordered_map<std::string, Symbol>> scopes_;
    std::unordered_map<std::string, FunctionSymbol> functions_;
    std::unordered_set<std::string> typeNames_;
    struct MatchContext {
        std::size_t closing{0};
        std::size_t bodyClosing{0};
        std::string selectorType;
        std::unordered_set<std::string> patterns;
        bool defaultSeen{false};
        bool inArmBody{false};
    };
    std::vector<MatchContext> matchContexts_;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> structFieldTypes_;
    std::string currentFunctionReturnType_;
    void collectFunctionSignatures();
    void collectTypeNames();
    const Token& peek(std::size_t offset = 0) const;
    bool atEnd() const;
    void pushScope();
    void popScope();
    bool declare(const Token& name, Symbol symbol);
    Symbol* resolve(const std::string& name);
    const Symbol* resolve(const std::string& name) const;
    std::string typeName(const Token& token) const;
    bool isSupportedType(const std::string& type, bool allowVoid) const;
    void checkReturnStatement();
    std::string literalType(const Token& token) const;
    std::string inferExpressionType(std::size_t begin, std::size_t end) const;
    std::string inferArrayElementType(std::size_t begin, std::size_t end) const;
    void refineArrayElementTypeAt(std::size_t callBegin, std::size_t end);
    void analyzeVariable();
    void analyzeFunction();
    void checkExpression(std::size_t begin, std::size_t end);
    void checkAssignment(std::size_t begin, std::size_t end);
};
}
