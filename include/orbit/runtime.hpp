#pragma once
#include "orbit/diagnostic.hpp"
#include "orbit/token.hpp"
#include "orbit/graphics.hpp"
#include "orbit/asset_engine.hpp"
#include <cstdint>
#include <chrono>
#include <iosfwd>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace orbit {
struct ArrayObject;
struct StructObject;
struct EnumValue {
    std::string type;
    std::string variant;
    bool operator==(const EnumValue&) const = default;
};
using RuntimeValue = std::variant<std::int64_t, double, bool, std::string,
    std::shared_ptr<ArrayObject>, std::shared_ptr<StructObject>, EnumValue>;
struct ArrayObject { std::vector<RuntimeValue> values; };
struct StructObject { std::string type; std::unordered_map<std::string, RuntimeValue> fields; };

class Interpreter {
public:
    Interpreter(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics, std::ostream& output, std::istream& input);
    Interpreter(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics, std::ostream& output);
    bool run();
private:
    struct Variable { RuntimeValue value; bool mutableValue{false}; SourceLocation location; };
    struct Parameter { std::string name; std::string type; SourceLocation location; };
    struct TypeField { std::string name; std::string type; SourceLocation location; };
    struct StructType { std::vector<TypeField> fields; };
    struct Function { std::string name; std::vector<Parameter> parameters; std::string returnType{"void"}; std::size_t bodyBegin{0}; std::size_t bodyEnd{0}; Token declarationToken; };
    const std::vector<Token>& tokens_;
    DiagnosticEngine& diagnostics_;
    std::ostream& output_;
    std::istream& input_;
    std::size_t current_{0};
    std::vector<std::unordered_map<std::string, Variable>> scopes_;
    std::unordered_map<std::string, Function> functions_;
    std::unordered_map<std::string, StructType> structTypes_;
    std::unordered_map<std::string, std::vector<std::string>> enumTypes_;
    std::size_t callDepth_{0};
    std::size_t maxCallDepth_{0};
    std::uint64_t statementsExecuted_{0};
    std::uint64_t functionCalls_{0};
    std::uint64_t loopIterations_{0};
    std::size_t resourceWarningLimitBytes_{64u * 1024u * 1024u};
    std::chrono::steady_clock::time_point runStarted_{};
    bool returned_{false}, returnHasValue_{false}, break_{false}, continue_{false};
    std::size_t loopDepth_{0};
    bool suppressInput_{false};
    GraphicsRuntime graphics_;
    AssetEngine assetEngine_;
    RuntimeValue returnValue_{std::int64_t{0}};
    const Token& peek(std::size_t offset = 0) const;
    bool atEnd() const;
    bool check(TokenKind kind) const;
    bool match(TokenKind kind);
    const Token& advance();
    bool consume(TokenKind kind, const std::string& message);
    void skipImports();
    void indexFunctions();
    void indexTypes();
    bool enterMain();
    RuntimeValue callFunction(const Function& function, const std::vector<RuntimeValue>& arguments, const Token& callToken);
    void executeBlock(bool createScope = true);
    void executeStatement();
    void skipStatement();
    void executeVariable();
    void executePrint();
    void executeAssignment();
    void executeReturn();
    void executeIf();
    void executeWhile();
    void executeLoop();
    void executeFor();
    void executeMatch();
    void executeForIncrement(std::size_t begin, std::size_t end);
    void executeBreakContinue(bool isBreak);
    std::size_t statementEnd(std::size_t start) const;
    RuntimeValue evaluateRange(std::size_t begin, std::size_t end);
    RuntimeValue expression();
    RuntimeValue logicalOr();
    RuntimeValue logicalAnd();
    RuntimeValue equality();
    RuntimeValue comparison();
    RuntimeValue term();
    RuntimeValue factor();
    RuntimeValue unary();
    RuntimeValue primary();
    RuntimeValue applyBinary(const Token& op, RuntimeValue left, RuntimeValue right);
    std::string valueToString(const RuntimeValue& value) const;
    bool truthy(const RuntimeValue& value) const;
    bool isNumeric(const RuntimeValue& value) const;
    bool valueMatchesType(const std::string& type, const RuntimeValue& value) const;
    double toNumber(const RuntimeValue& value, const Token& at);
    Variable* resolve(const std::string& name);
    void runtimeError(const Token& token, const std::string& message);
    void synchronize();
    std::int64_t elapsedMilliseconds() const;
    std::size_t estimatedRuntimeMemoryBytes() const;
    void resetProfiler();
};
}
