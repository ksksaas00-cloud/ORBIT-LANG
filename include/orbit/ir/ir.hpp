#pragma once

#include "orbit/token.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <iosfwd>
#include <string>
#include <variant>
#include <utility>
#include <vector>

namespace orbit::ir {

enum class TypeKind { Void, Bool, I64, F64, String, Array, Struct, Enum, Pointer, Any };

struct Type {
    TypeKind kind{TypeKind::Void};
    std::string name;

    static Type voidType() { return {TypeKind::Void, {}}; }
    static Type boolType() { return {TypeKind::Bool, {}}; }
    static Type i64Type() { return {TypeKind::I64, {}}; }
    static Type f64Type() { return {TypeKind::F64, {}}; }
    static Type stringType() { return {TypeKind::String, {}}; }
    static Type arrayType(std::string element = {}) { return {TypeKind::Array, std::move(element)}; }
    static Type named(TypeKind kind, std::string name) { return {kind, std::move(name)}; }

    bool operator==(const Type&) const = default;
};

using ValueId = std::uint32_t;
using BlockId = std::uint32_t;

struct Value {
    ValueId id{0};
    Type type;
    std::string name;
};

struct ValueRef { ValueId id{0}; };
struct Constant {
    Type type;
    std::variant<std::int64_t, double, bool, std::string> value;
};
using Operand = std::variant<ValueRef, Constant>;

enum class Opcode {
    Constant, Add, Subtract, Multiply, Divide, Modulo, Not,
    Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual,
    Alloca, Load, Store, Call, ArrayCreate, ArrayGet, ArraySet, Length,
    StringGet, EnumCreate, StructCreate, FieldGet, FieldSet,
    Phi, IntrinsicCall, ExternalCall,
    GraphicsWindowCreate, GraphicsWindowClear, GraphicsWindowRect, GraphicsWindowText,
    GraphicsWindowPresent, GraphicsWindowPoll, GraphicsWindowClose,
    GraphicsWindowSetTitle, GraphicsWindowSetSize, GraphicsWindowDelay,
    GraphicsInputKeyDown, GraphicsInputKeyPressed, GraphicsInputText,
    GraphicsInputMouseX, GraphicsInputMouseY, GraphicsInputMouseDown, GraphicsInputMousePressed,
    Graphics3DCamera, Graphics3DLine, Graphics3DCube, Graphics3DTriangle, Graphics3DSolidCube,
    Graphics3DSetRenderDistance, Graphics3DSetWireframe, Graphics3DSetVsync, Graphics3DSetFpsLimit,
    IntToFloat, FloatToInt,
    Branch, ConditionalBranch, Return
};

struct PhiIncoming { BlockId predecessor{0}; Operand value{ValueRef{0}}; };
struct Instruction {
    Opcode opcode{Opcode::Return};
    std::optional<Value> result;
    std::vector<Operand> operands;
    std::vector<BlockId> targets;
    std::string symbol;
    SourceLocation location;
    std::vector<PhiIncoming> incoming;
};

struct BasicBlock {
    BlockId id{0};
    std::string name;
    std::vector<Instruction> instructions;
};

struct Function {
    std::string name;
    Type returnType{Type::voidType()};
    std::vector<Value> parameters;
    std::vector<BasicBlock> blocks;
};

struct StructFieldDefinition { std::string name; Type type; };
struct StructDefinition { std::string name; std::vector<StructFieldDefinition> fields; };
struct EnumDefinition { std::string name; std::vector<std::string> variants; };
struct ExternalFunctionDefinition { std::string name; Type returnType{Type::voidType()}; std::vector<Type> parameters; std::string callingConvention{"c"}; };

struct Module {
    std::string name;
    std::vector<StructDefinition> structTypes;
    std::vector<EnumDefinition> enumTypes;
    std::vector<ExternalFunctionDefinition> externalFunctions;
    std::vector<Function> functions;
};

struct VerificationError {
    std::string function;
    std::string block;
    std::size_t instructionIndex{0};
    std::string message;
    SourceLocation location;
};


class Builder {
public:
    explicit Builder(std::string moduleName = {}) { module_.name = std::move(moduleName); }

    // Returned references are valid only until the next addFunction call.
    Function& addFunction(std::string name, Type returnType, std::vector<Value> parameters = {});
    BlockId addBlock(std::string name);
    void setInsertPoint(BlockId block);
    Value emitValue(Opcode opcode, Type resultType, std::vector<Operand> operands = {},
                    std::string symbol = {}, SourceLocation location = {});
    void emit(Opcode opcode, std::vector<Operand> operands = {},
              std::vector<BlockId> targets = {}, std::string symbol = {},
              SourceLocation location = {});
    Value emitPhi(Type resultType, std::vector<PhiIncoming> incoming,
                  std::string name = {}, SourceLocation location = {});
    Module finish() && { return std::move(module_); }

private:
    Module module_;
    std::optional<std::size_t> currentFunction_;
    std::optional<BlockId> insertBlock_;
    ValueId nextValue_{0};
    BlockId nextBlock_{0};
    BasicBlock& currentBlock();
};

const char* typeKindName(TypeKind kind) noexcept;
const char* opcodeName(Opcode opcode) noexcept;
std::string typeName(const Type& type);

bool verify(const Module& module, std::vector<VerificationError>& errors);
void dump(const Module& module, std::ostream& out);

} // namespace orbit::ir
