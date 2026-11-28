#include "orbit/ir/lowering.hpp"

#include <algorithm>
#include <charconv>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace orbit::ir {
namespace {

std::optional<Type> sourceType(TokenKind kind) {
    switch (kind) {
    case TokenKind::KwVoid: return Type::voidType();
    case TokenKind::KwBool: return Type::boolType();
    case TokenKind::KwInt: return Type::i64Type();
    case TokenKind::KwFloat: return Type::f64Type();
    case TokenKind::KwString: return Type::stringType();
    default: return std::nullopt;
    }
}

using StructDefinitions = std::unordered_map<std::string, StructDefinition>;
using EnumDefinitions = std::unordered_map<std::string, EnumDefinition>;

std::optional<Type> sourceType(const Token& token, const StructDefinitions& structs,
                               const EnumDefinitions& enums) {
    if (token.kind == TokenKind::Identifier) {
        if (token.lexeme == "array") return Type::arrayType("any");
        if (structs.contains(token.lexeme)) return Type::named(TypeKind::Struct, token.lexeme);
        if (enums.contains(token.lexeme)) return Type::named(TypeKind::Enum, token.lexeme);
    }
    return sourceType(token.kind);
}

bool compatibleType(const Type& expected, const Type& actual) {
    return expected == actual ||
        (expected.kind == TypeKind::Array && expected.name == "any" && actual.kind == TypeKind::Array);
}

struct GraphicsCallSignature { Opcode opcode; std::vector<Type> parameters; Type result; };
std::optional<GraphicsCallSignature> graphicsCallSignature(const std::string& name) {
    const auto i=Type::i64Type(); const auto b=Type::boolType(); const auto s=Type::stringType();
    if(name=="og_window.create"||name=="gfx_window") return GraphicsCallSignature{Opcode::GraphicsWindowCreate,{s,i,i},i};
    if(name=="og_window.clear"||name=="gfx_clear") return GraphicsCallSignature{Opcode::GraphicsWindowClear,{i,i,i,i},i};
    if(name=="og_window.rect"||name=="gfx_rect") return GraphicsCallSignature{Opcode::GraphicsWindowRect,{i,i,i,i,i,i,i,i},i};
    if(name=="og_window.text") return GraphicsCallSignature{Opcode::GraphicsWindowText,{i,i,i,s,i,i,i},i};
    if(name=="og_window.present"||name=="gfx_present") return GraphicsCallSignature{Opcode::GraphicsWindowPresent,{i},i};
    if(name=="og_window.poll"||name=="og_window.is_open"||name=="gfx_poll") return GraphicsCallSignature{Opcode::GraphicsWindowPoll,{i},b};
    if(name=="og_window.close"||name=="gfx_close") return GraphicsCallSignature{Opcode::GraphicsWindowClose,{i},i};
    if(name=="og_window.set_title") return GraphicsCallSignature{Opcode::GraphicsWindowSetTitle,{i,s},i};
    if(name=="og_window.set_size") return GraphicsCallSignature{Opcode::GraphicsWindowSetSize,{i,i,i},i};
    if(name=="og_window.delay"||name=="gfx_delay") return GraphicsCallSignature{Opcode::GraphicsWindowDelay,{i},i};
    if(name=="og_input.key_down") return GraphicsCallSignature{Opcode::GraphicsInputKeyDown,{i,s},b};
    if(name=="og_input.key_pressed") return GraphicsCallSignature{Opcode::GraphicsInputKeyPressed,{i,s},b};
    if(name=="og_input.text_input") return GraphicsCallSignature{Opcode::GraphicsInputText,{i},s};
    if(name=="og_input.mouse_x") return GraphicsCallSignature{Opcode::GraphicsInputMouseX,{i},i};
    if(name=="og_input.mouse_y") return GraphicsCallSignature{Opcode::GraphicsInputMouseY,{i},i};
    if(name=="og_input.mouse_down") return GraphicsCallSignature{Opcode::GraphicsInputMouseDown,{i,i},b};
    if(name=="og_input.mouse_pressed") return GraphicsCallSignature{Opcode::GraphicsInputMousePressed,{i,i},b};
    const Type n{TypeKind::Any,{}};
    if(name=="og3d.camera") return GraphicsCallSignature{Opcode::Graphics3DCamera,{i,n,n,n,n,n,n},i};
    if(name=="og3d.line") return GraphicsCallSignature{Opcode::Graphics3DLine,{i,n,n,n,n,n,n,i,i,i},i};
    if(name=="og3d.cube") return GraphicsCallSignature{Opcode::Graphics3DCube,{i,n,n,n,n,i,i,i},i};
    if(name=="og3d.solid_cube") return GraphicsCallSignature{Opcode::Graphics3DSolidCube,{i,n,n,n,n,i,i,i},i};
    if(name=="og3d.triangle") return GraphicsCallSignature{Opcode::Graphics3DTriangle,{i,n,n,n,n,n,n,n,n,n,i,i,i},i};
    if(name=="og3d.set_render_distance") return GraphicsCallSignature{Opcode::Graphics3DSetRenderDistance,{i,n},i};
    if(name=="og3d.set_wireframe") return GraphicsCallSignature{Opcode::Graphics3DSetWireframe,{i,b},i};
    if(name=="og3d.set_vsync") return GraphicsCallSignature{Opcode::Graphics3DSetVsync,{i,b},i};
    if(name=="og3d.set_fps_limit") return GraphicsCallSignature{Opcode::Graphics3DSetFpsLimit,{i,i},i};
    return std::nullopt;
}

std::optional<Type> typeFromName(const std::string& name) {
    if (name == "i64") return Type::i64Type();
    if (name == "f64") return Type::f64Type();
    if (name == "bool") return Type::boolType();
    if (name == "string") return Type::stringType();
    if (name == "any") return Type{TypeKind::Any, {}};
    if (name.rfind("array<", 0) == 0 && name.size() > 7 && name.back() == '>')
        return Type::arrayType(name.substr(6, name.size() - 7));
    if (name.rfind("struct<", 0) == 0 && name.size() > 8 && name.back() == '>')
        return Type::named(TypeKind::Struct, name.substr(7, name.size() - 8));
    if (name.rfind("enum<", 0) == 0 && name.size() > 6 && name.back() == '>')
        return Type::named(TypeKind::Enum, name.substr(5, name.size() - 6));
    return std::nullopt;
}

struct ExprValue {
    Value value;
};

struct FunctionSignature {
    std::vector<Type> parameters;
    Type returnType{Type::voidType()};
};
using FunctionSignatures = std::unordered_map<std::string, FunctionSignature>;

class FunctionLowerer {
public:
    FunctionLowerer(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics,
                    Builder& builder, const AstNode& function,
                    const FunctionSignatures& signatures,
                    StructDefinitions& structDefinitions,
                    const EnumDefinitions& enumDefinitions)
        : tokens_(tokens), diagnostics_(diagnostics), builder_(builder), function_(function),
          signatures_(signatures), structDefinitions_(structDefinitions), enumDefinitions_(enumDefinitions) {}

    bool run() {
        if (!parseSignature()) return false;
        builder_.addFunction(function_.name, returnType_, parameters_);
        currentBlock_ = builder_.addBlock("entry");
        if (!lowerBlock(*body_, false)) return false;
        if (!terminated_) {
            if (returnType_.kind != TypeKind::Void) {
                report(function_.location, "non-void function may reach the end without returning a value");
                return false;
            }
            builder_.emit(Opcode::Return, {}, {}, {}, function_.location);
        }
        return true;
    }

private:
    const std::vector<Token>& tokens_;
    DiagnosticEngine& diagnostics_;
    Builder& builder_;
    const AstNode& function_;
    const FunctionSignatures& signatures_;
    StructDefinitions& structDefinitions_;
    const EnumDefinitions& enumDefinitions_;
    const AstNode* body_{nullptr};
    Type returnType_{Type::voidType()};
    std::vector<Value> parameters_;
    std::unordered_map<std::string, Value> variables_;
    std::unordered_map<std::string, Value> mutableSlots_;
    bool terminated_{false};
    BlockId currentBlock_{0};
    struct LoopTargets { BlockId continueTarget; BlockId breakTarget; bool hasBreak{false}; };
    std::vector<LoopTargets> loopTargets_;

    void report(const SourceLocation& location, std::string message) {
        diagnostics_.report(location, std::move(message));
    }

    bool inRange(std::size_t index) const {
        return index < tokens_.size() && index >= function_.firstToken && index <= function_.lastToken;
    }

    bool parseSignature() {
        if (function_.firstToken >= tokens_.size() || function_.lastToken >= tokens_.size() ||
            function_.firstToken > function_.lastToken) {
            report(function_.location, "invalid function token range in AST");
            return false;
        }
        std::size_t i = function_.firstToken + 2; // fn, name
        if (!inRange(i) || tokens_[i].kind != TokenKind::LeftParen) {
            report(function_.location, "malformed function signature in AST");
            return false;
        }
        ++i;
        ValueId nextId = 0;
        while (inRange(i) && tokens_[i].kind != TokenKind::RightParen) {
            if (tokens_[i].kind != TokenKind::Identifier || !inRange(i + 1) ||
                tokens_[i + 1].kind != TokenKind::Colon || !inRange(i + 2)) {
                report(tokens_[i].location, "current IR lowering requires named, explicitly typed parameters");
                return false;
            }
            const auto type = sourceType(tokens_[i + 2], structDefinitions_, enumDefinitions_);
            if (!type || type->kind == TypeKind::Void) {
                report(tokens_[i + 2].location, "parameter type is not supported by REV14.2 IR lowering");
                return false;
            }
            Value parameter{nextId++, *type, tokens_[i].lexeme};
            if (variables_.contains(parameter.name)) {
                report(tokens_[i].location, "duplicate parameter name during IR lowering");
                return false;
            }
            variables_.emplace(parameter.name, parameter);
            parameters_.push_back(parameter);
            i += 3;
            if (inRange(i) && tokens_[i].kind == TokenKind::Comma) ++i;
            else if (inRange(i) && tokens_[i].kind != TokenKind::RightParen) {
                report(tokens_[i].location, "malformed parameter list during IR lowering");
                return false;
            }
        }
        if (!inRange(i) || tokens_[i].kind != TokenKind::RightParen) {
            report(function_.location, "unterminated parameter list in AST");
            return false;
        }
        ++i;
        if (inRange(i) && tokens_[i].kind == TokenKind::Arrow) {
            if (!inRange(i + 1)) {
                report(tokens_[i].location, "missing function return type");
                return false;
            }
            const auto type = sourceType(tokens_[i + 1], structDefinitions_, enumDefinitions_);
            if (!type) {
                report(tokens_[i + 1].location, "return type is not supported by REV14.2 IR lowering");
                return false;
            }
            returnType_ = *type;
        }
        for (const auto& child : function_.children) {
            if (child.kind == AstNodeKind::Block) {
                if (body_) {
                    report(child.location, "function AST contains more than one body block");
                    return false;
                }
                body_ = &child;
            }
        }
        if (!body_) {
            report(function_.location, "function AST has no body block");
            return false;
        }
        return true;
    }

    bool lowerStatement(const AstNode& statement) {
        const auto begin = statement.firstToken;
        const auto end = statement.lastToken;
        if (begin > end || end >= tokens_.size()) {
            report(statement.location, "invalid statement token range in AST");
            return false;
        }
        if (tokens_[begin].kind == TokenKind::Semicolon) return true;
        if (tokens_[begin].kind == TokenKind::KwLet || tokens_[begin].kind == TokenKind::KwVar ||
            tokens_[begin].kind == TokenKind::KwConst) return lowerVariable(begin, end);
        if (tokens_[begin].kind == TokenKind::KwReturn) return lowerReturn(begin, end);
        if (tokens_[begin].kind == TokenKind::KwIf) return lowerIf(statement);
        if (tokens_[begin].kind == TokenKind::KwWhile) return lowerWhile(statement);
        if (tokens_[begin].kind == TokenKind::KwFor) return lowerFor(statement);
        if (tokens_[begin].kind == TokenKind::KwMatch) return lowerMatch(statement);
        if (tokens_[begin].kind == TokenKind::KwLoop) return lowerLoop(statement);
        if (tokens_[begin].kind == TokenKind::KwBreak) return lowerLoopControl(statement, false);
        if (tokens_[begin].kind == TokenKind::KwContinue) return lowerLoopControl(statement, true);
        if (tokens_[begin].kind == TokenKind::Identifier && begin + 1 <= end) {
            std::size_t callParen=begin+1;
            while(callParen+1<=end && tokens_[callParen].kind==TokenKind::Dot &&
                  tokens_[callParen+1].kind==TokenKind::Identifier) callParen+=2;
            if(callParen<=end && tokens_[callParen].kind==TokenKind::LeftParen)
                return lowerCallStatement(begin,end);
        }
        if (tokens_[begin].kind == TokenKind::Identifier && begin + 1 <= end &&
            (tokens_[begin + 1].kind == TokenKind::LeftBracket || tokens_[begin + 1].kind == TokenKind::Dot ||
             tokens_[begin + 1].kind == TokenKind::Equal || tokens_[begin + 1].kind == TokenKind::PlusEqual ||
             tokens_[begin + 1].kind == TokenKind::MinusEqual || tokens_[begin + 1].kind == TokenKind::StarEqual ||
             tokens_[begin + 1].kind == TokenKind::SlashEqual))
            return lowerAssignment(begin, end);
        if (tokens_[begin].kind == TokenKind::LeftBrace) {
            if (statement.children.size() != 1 || statement.children.front().kind != AstNodeKind::Block) {
                report(statement.location, "malformed nested block in AST");
                return false;
            }
            return lowerBlock(statement.children.front(), true);
        }
        report(statement.location,
            "statement is not yet supported by current AST-to-IR lowering (supported: declarations, structs, enums, if/else, while, C-style for, array/string for-in, loop, break, continue, calls, array indexing, assignments, and return)");
        return false;
    }

    bool lowerVariable(std::size_t begin, std::size_t end) {
        if (begin + 1 > end || tokens_[begin + 1].kind != TokenKind::Identifier) {
            report(tokens_[begin].location, "malformed variable declaration in AST");
            return false;
        }
        const Token& name = tokens_[begin + 1];
        std::size_t equal = begin + 2;
        std::optional<Type> declared;
        if (equal <= end && tokens_[equal].kind == TokenKind::Colon) {
            if (equal + 1 > end) {
                report(name.location, "missing declared variable type");
                return false;
            }
            declared = sourceType(tokens_[equal + 1], structDefinitions_, enumDefinitions_);
            if (!declared || declared->kind == TypeKind::Void) {
                report(tokens_[equal + 1].location, "variable type is not supported by REV14.2 IR lowering");
                return false;
            }
            equal += 2;
        }
        if (equal > end || tokens_[equal].kind != TokenKind::Equal) {
            report(name.location, "current IR lowering requires an initializer for each local variable");
            return false;
        }
        const auto exprEnd = tokens_[end].kind == TokenKind::Semicolon ? end : end + 1;
        auto value = expression(equal + 1, exprEnd);
        if (!value) return false;
        if (declared && *declared != value->value.type &&
            !(declared->kind == TypeKind::Array && declared->name == "any" && value->value.type.kind == TypeKind::Array)) {
            report(name.location, "initializer type does not match the declared variable type");
            return false;
        }
        if (tokens_[begin].kind == TokenKind::KwVar) {
            Value slot = builder_.emitValue(Opcode::Alloca,
                Type::named(TypeKind::Pointer, typeName(value->value.type)), {}, {}, name.location);
            builder_.emit(Opcode::Store, {ValueRef{slot.id}, ValueRef{value->value.id}}, {}, {}, name.location);
            mutableSlots_.insert_or_assign(name.lexeme, std::move(slot));
            variables_.erase(name.lexeme);
        } else {
            Value local = value->value;
            local.name = name.lexeme;
            variables_.insert_or_assign(name.lexeme, std::move(local));
            mutableSlots_.erase(name.lexeme);
        }
        return true;
    }

    bool blockAlwaysTerminates(const AstNode& block) const {
        for (const auto& statement : block.children) {
            if (statement.firstToken >= tokens_.size()) return false;
            const auto kind = tokens_[statement.firstToken].kind;
            if (kind == TokenKind::KwReturn || kind == TokenKind::KwBreak ||
                kind == TokenKind::KwContinue) return true;
            if (kind == TokenKind::LeftBrace && statement.children.size() == 1 &&
                blockAlwaysTerminates(statement.children.front())) return true;
            if (kind == TokenKind::KwIf && statement.children.size() == 2 &&
                blockAlwaysTerminates(statement.children[0]) && blockAlwaysTerminates(statement.children[1]))
                return true;
        }
        return false;
    }

    bool lowerBlock(const AstNode& block, bool scoped) {
        auto savedVariables = variables_;
        auto savedMutableSlots = mutableSlots_;
        for (const auto& statement : block.children) {
            if (terminated_) {
                report(statement.location, "unreachable statement after a terminating statement");
                if (scoped) {
                    variables_ = std::move(savedVariables);
                    mutableSlots_ = std::move(savedMutableSlots);
                }
                return false;
            }
            if (!lowerStatement(statement)) {
                if (scoped) {
                    variables_ = std::move(savedVariables);
                    mutableSlots_ = std::move(savedMutableSlots);
                }
                return false;
            }
        }
        if (scoped) {
            variables_ = std::move(savedVariables);
            mutableSlots_ = std::move(savedMutableSlots);
        }
        return true;
    }

    bool lowerWhile(const AstNode& statement) {
        const auto begin = statement.firstToken;
        if (begin + 1 > statement.lastToken || tokens_[begin + 1].kind != TokenKind::LeftParen ||
            statement.children.size() != 1) {
            report(statement.location, "REV13 while lowering requires a condition and one braced body");
            return false;
        }
        std::size_t close = begin + 2;
        unsigned depth = 1;
        for (; close <= statement.lastToken; ++close) {
            if (tokens_[close].kind == TokenKind::LeftParen) ++depth;
            else if (tokens_[close].kind == TokenKind::RightParen && --depth == 0) break;
        }
        if (close > statement.lastToken || close == begin + 2) {
            report(statement.location, "while condition is missing or has unmatched parentheses");
            return false;
        }
        const BlockId conditionBlock = builder_.addBlock("while.cond");
        const BlockId bodyBlock = builder_.addBlock("while.body");
        const BlockId exitBlock = builder_.addBlock("while.exit");
        builder_.setInsertPoint(currentBlock_);
        builder_.emit(Opcode::Branch, {}, {conditionBlock}, {}, tokens_[begin].location);

        builder_.setInsertPoint(conditionBlock);
        currentBlock_ = conditionBlock;
        terminated_ = false;
        auto condition = expression(begin + 2, close);
        if (!condition) return false;
        if (condition->value.type.kind != TypeKind::Bool) {
            report(tokens_[begin].location, "while condition must have bool type");
            return false;
        }
        builder_.emit(Opcode::ConditionalBranch, {ValueRef{condition->value.id}},
                      {bodyBlock, exitBlock}, {}, tokens_[begin].location);

        auto outerVariables = variables_;
        auto outerMutableSlots = mutableSlots_;
        loopTargets_.push_back({conditionBlock, exitBlock});
        builder_.setInsertPoint(bodyBlock);
        currentBlock_ = bodyBlock;
        terminated_ = false;
        if (!lowerBlock(statement.children.front(), true)) { loopTargets_.pop_back(); return false; }
        loopTargets_.pop_back();
        if (!terminated_) {
            builder_.emit(Opcode::Branch, {}, {conditionBlock}, {}, statement.children.front().location);
        }
        variables_ = std::move(outerVariables);
        mutableSlots_ = std::move(outerMutableSlots);
        builder_.setInsertPoint(exitBlock);
        currentBlock_ = exitBlock;
        terminated_ = false;
        return true;
    }

    bool lowerMatch(const AstNode& statement) {
        const auto begin = statement.firstToken;
        if (begin + 1 > statement.lastToken || tokens_[begin + 1].kind != TokenKind::LeftParen ||
            statement.children.size() != 1 || statement.children.front().kind != AstNodeKind::Block) {
            report(statement.location, "REV13 match lowering requires a parenthesized value and braced arms");
            return false;
        }
        std::size_t close = begin + 2;
        unsigned depth = 1;
        for (; close <= statement.lastToken; ++close) {
            if (tokens_[close].kind == TokenKind::LeftParen) ++depth;
            else if (tokens_[close].kind == TokenKind::RightParen && --depth == 0) break;
        }
        if (close > statement.lastToken || close == begin + 2 || close + 1 > statement.lastToken ||
            tokens_[close + 1].kind != TokenKind::LeftBrace) {
            report(statement.location, "malformed match value or arm block");
            return false;
        }
        auto selector = expression(begin + 2, close);
        if (!selector) return false;
        if (selector->value.type.kind != TypeKind::I64 && selector->value.type.kind != TypeKind::String &&
            selector->value.type.kind != TypeKind::Enum) {
            report(tokens_[begin].location, "match supports int, string, and enum values");
            return false;
        }

        const auto& arms = statement.children.front().children;
        if (arms.empty()) {
            report(statement.location, "match requires at least one arm");
            return false;
        }
        struct MatchArm { const AstNode* node; bool isDefault; Operand pattern; };
        std::vector<MatchArm> parsedArms;
        parsedArms.reserve(arms.size());
        bool hasDefault = false;
        for (const auto& arm : arms) {
            if (arm.children.size() != 1 || arm.children.front().kind != AstNodeKind::Block) {
                report(arm.location, "malformed match arm body in AST");
                return false;
            }
            std::size_t arrow = arm.firstToken;
            while (arrow <= arm.lastToken && tokens_[arrow].kind != TokenKind::FatArrow) ++arrow;
            if (arrow > arm.lastToken) {
                report(arm.location, "match arm is missing '=>'");
                return false;
            }
            const auto patternBegin = arm.firstToken;
            if (patternBegin >= arrow) {
                report(arm.location, "match arm pattern is empty");
                return false;
            }
            if (tokens_[patternBegin].kind == TokenKind::Identifier && tokens_[patternBegin].lexeme == "_") {
                if (hasDefault) {
                    report(tokens_[patternBegin].location, "duplicate default match arm");
                    return false;
                }
                hasDefault = true;
                if (&arm != &arms.back()) {
                    report(tokens_[patternBegin].location, "default match arm must be last");
                    return false;
                }
                parsedArms.push_back({&arm, true, Constant{Type::voidType(), std::int64_t{0}}});
                continue;
            }
            if (hasDefault) {
                report(arm.location, "match arm cannot follow the default arm");
                return false;
            }
            if (selector->value.type.kind == TypeKind::Enum) {
                if (patternBegin + 3 != arrow || tokens_[patternBegin].kind != TokenKind::Identifier ||
                    tokens_[patternBegin].lexeme != selector->value.type.name || tokens_[patternBegin + 1].kind != TokenKind::Dot ||
                    tokens_[patternBegin + 2].kind != TokenKind::Identifier) {
                    report(tokens_[patternBegin].location, "enum match pattern must be Type.Variant");
                    return false;
                }
                const auto definition = enumDefinitions_.find(selector->value.type.name);
                const std::string variant = tokens_[patternBegin + 2].lexeme;
                if (definition == enumDefinitions_.end() || std::find(definition->second.variants.begin(), definition->second.variants.end(), variant) == definition->second.variants.end()) {
                    report(tokens_[patternBegin + 2].location, "unknown enum match variant '" + variant + "'");
                    return false;
                }
                Value patternValue = builder_.emitValue(Opcode::EnumCreate, selector->value.type, {}, variant, tokens_[patternBegin].location);
                parsedArms.push_back({&arm, false, ValueRef{patternValue.id}});
            } else if (selector->value.type.kind == TypeKind::I64) {
                std::size_t numberToken = patternBegin;
                bool negative = false;
                if (tokens_[numberToken].kind == TokenKind::Minus) { negative = true; ++numberToken; }
                if (numberToken + 1 != arrow || tokens_[numberToken].kind != TokenKind::Integer) {
                    report(tokens_[patternBegin].location, "int match value requires an integer pattern");
                    return false;
                }
                std::int64_t number = 0;
                const auto* first = tokens_[numberToken].lexeme.data();
                const auto* last = first + tokens_[numberToken].lexeme.size();
                const auto parsed = std::from_chars(first, last, number);
                if (parsed.ec != std::errc{} || parsed.ptr != last ||
                    (negative && number == std::numeric_limits<std::int64_t>::min())) {
                    report(tokens_[numberToken].location, "integer match pattern is outside the supported i64 range");
                    return false;
                }
                if (negative) number = -number;
                parsedArms.push_back({&arm, false,
                    Constant{Type::i64Type(), number}});
            } else {
                if (patternBegin + 1 != arrow || tokens_[patternBegin].kind != TokenKind::String) {
                    report(tokens_[patternBegin].location, "string match value requires a string pattern");
                    return false;
                }
                const auto& lexeme = tokens_[patternBegin].lexeme;
                std::string decoded;
                if (lexeme.size() < 2 || lexeme.front() != '"' || lexeme.back() != '"') {
                    report(tokens_[patternBegin].location, "malformed string match pattern");
                    return false;
                }
                for (std::size_t i = 1; i + 1 < lexeme.size(); ++i) {
                    char ch = lexeme[i];
                    if (ch == '\\' && i + 2 < lexeme.size()) {
                        const char escaped = lexeme[++i];
                        switch (escaped) {
                        case 'n': decoded.push_back('\n'); break;
                        case 'r': decoded.push_back('\r'); break;
                        case 't': decoded.push_back('\t'); break;
                        case '0': decoded.push_back('\0'); break;
                        case '\\': decoded.push_back('\\'); break;
                        case '"': decoded.push_back('"'); break;
                        default: decoded.push_back(escaped); break;
                        }
                    } else decoded.push_back(ch);
                }
                parsedArms.push_back({&arm, false,
                    Constant{Type::stringType(), std::move(decoded)}});
            }
        }

        const auto outerVariables = variables_;
        const auto outerMutableSlots = mutableSlots_;
        const BlockId mergeBlock = builder_.addBlock("match.merge");
        std::vector<BlockId> armBlocks;
        armBlocks.reserve(parsedArms.size());
        for (std::size_t i = 0; i < parsedArms.size(); ++i)
            armBlocks.push_back(builder_.addBlock("match.arm." + std::to_string(i)));

        BlockId testBlock = currentBlock_;
        bool anyFallthrough = !hasDefault;
        for (std::size_t i = 0; i < parsedArms.size(); ++i) {
            const auto& arm = parsedArms[i];
            const bool last = i + 1 == parsedArms.size();
            BlockId nextTest = mergeBlock;
            if (!last) nextTest = builder_.addBlock("match.test." + std::to_string(i));
            builder_.setInsertPoint(testBlock);
            if (arm.isDefault) {
                builder_.emit(Opcode::Branch, {}, {armBlocks[i]}, {}, arm.node->location);
            } else {
                auto compare = builder_.emitValue(Opcode::Equal, Type::boolType(),
                    {ValueRef{selector->value.id}, arm.pattern}, {}, arm.node->location);
                builder_.emit(Opcode::ConditionalBranch, {ValueRef{compare.id}},
                    {armBlocks[i], nextTest}, {}, arm.node->location);
            }

            variables_ = outerVariables;
            mutableSlots_ = outerMutableSlots;
            builder_.setInsertPoint(armBlocks[i]);
            currentBlock_ = armBlocks[i];
            terminated_ = false;
            if (!lowerBlock(arm.node->children.front(), true)) return false;
            if (!terminated_) {
                builder_.emit(Opcode::Branch, {}, {mergeBlock}, {}, arm.node->location);
                anyFallthrough = true;
            }
            testBlock = nextTest;
        }
        variables_ = outerVariables;
        mutableSlots_ = outerMutableSlots;
        builder_.setInsertPoint(mergeBlock);
        currentBlock_ = mergeBlock;
        if (!anyFallthrough) {
            builder_.emit(Opcode::Branch, {}, {mergeBlock}, {}, statement.location);
            terminated_ = true;
        } else {
            terminated_ = false;
        }
        return true;
    }

    bool lowerFor(const AstNode& statement) {
        const auto begin = statement.firstToken;
        if (begin + 1 > statement.lastToken || tokens_[begin + 1].kind != TokenKind::LeftParen ||
            statement.children.size() != 1 || statement.children.front().kind != AstNodeKind::Block) {
            report(statement.location, "REV14.2 for lowering requires a parenthesized header and braced body");
            return false;
        }
        std::size_t close = begin + 2;
        unsigned parenDepth = 1;
        for (; close <= statement.lastToken; ++close) {
            if (tokens_[close].kind == TokenKind::LeftParen) ++parenDepth;
            else if (tokens_[close].kind == TokenKind::RightParen && --parenDepth == 0) break;
        }
        if (close > statement.lastToken) {
            report(statement.location, "for header has unmatched parentheses");
            return false;
        }
        if (begin + 4 < close && tokens_[begin + 2].kind == TokenKind::Identifier &&
            tokens_[begin + 3].kind == TokenKind::Identifier && tokens_[begin + 3].lexeme == "in") {
            return lowerForIn(statement, begin + 2, begin + 4, close);
        }

        std::size_t firstSemi = close;
        std::size_t secondSemi = close;
        unsigned nestedParens = 0;
        for (std::size_t i = begin + 2; i < close; ++i) {
            if (tokens_[i].kind == TokenKind::LeftParen) ++nestedParens;
            else if (tokens_[i].kind == TokenKind::RightParen && nestedParens) --nestedParens;
            else if (tokens_[i].kind == TokenKind::Semicolon && nestedParens == 0) {
                if (firstSemi == close) firstSemi = i;
                else { secondSemi = i; break; }
            }
        }
        if (firstSemi == close || secondSemi == close) {
            report(statement.location, "C-style for header requires two ';' separators");
            return false;
        }

        const auto outerVariables = variables_;
        const auto outerMutableSlots = mutableSlots_;
        const std::size_t initBegin = begin + 2;
        if (initBegin < firstSemi) {
            const auto firstKind = tokens_[initBegin].kind;
            if (firstKind == TokenKind::KwLet || firstKind == TokenKind::KwVar || firstKind == TokenKind::KwConst) {
                if (!lowerVariable(initBegin, firstSemi)) return false;
            } else if (firstKind == TokenKind::Identifier && initBegin + 1 < firstSemi &&
                       (tokens_[initBegin + 1].kind == TokenKind::Equal ||
                        tokens_[initBegin + 1].kind == TokenKind::PlusEqual ||
                        tokens_[initBegin + 1].kind == TokenKind::MinusEqual ||
                        tokens_[initBegin + 1].kind == TokenKind::StarEqual ||
                        tokens_[initBegin + 1].kind == TokenKind::SlashEqual)) {
                if (!lowerAssignment(initBegin, firstSemi)) return false;
            } else {
                auto init = expression(initBegin, firstSemi);
                if (!init) return false;
                if (init->value.type.kind == TypeKind::Void) {
                    report(tokens_[initBegin].location, "void call cannot be used as a for initializer value");
                    return false;
                }
            }
        }

        const BlockId conditionBlock = builder_.addBlock("for.cond");
        const BlockId bodyBlock = builder_.addBlock("for.body");
        const BlockId incrementBlock = builder_.addBlock("for.inc");
        const BlockId exitBlock = builder_.addBlock("for.exit");
        builder_.setInsertPoint(currentBlock_);
        builder_.emit(Opcode::Branch, {}, {conditionBlock}, {}, statement.location);

        builder_.setInsertPoint(conditionBlock);
        currentBlock_ = conditionBlock;
        terminated_ = false;
        if (firstSemi + 1 == secondSemi) {
            auto alwaysTrue = builder_.emitValue(Opcode::Constant, Type::boolType(),
                {Constant{Type::boolType(), true}}, {}, statement.location);
            builder_.emit(Opcode::ConditionalBranch, {ValueRef{alwaysTrue.id}},
                          {bodyBlock, exitBlock}, {}, statement.location);
        } else {
            auto condition = expression(firstSemi + 1, secondSemi);
            if (!condition) return false;
            if (condition->value.type.kind != TypeKind::Bool) {
                report(tokens_[firstSemi + 1].location, "for condition must have bool type");
                return false;
            }
            builder_.emit(Opcode::ConditionalBranch, {ValueRef{condition->value.id}},
                          {bodyBlock, exitBlock}, {}, statement.location);
        }

        loopTargets_.push_back({incrementBlock, exitBlock, false});
        builder_.setInsertPoint(bodyBlock);
        currentBlock_ = bodyBlock;
        terminated_ = false;
        if (!lowerBlock(statement.children.front(), true)) {
            loopTargets_.pop_back();
            return false;
        }
        if (!terminated_) builder_.emit(Opcode::Branch, {}, {incrementBlock}, {}, statement.location);

        builder_.setInsertPoint(incrementBlock);
        currentBlock_ = incrementBlock;
        terminated_ = false;
        const std::size_t incrementBegin = secondSemi + 1;
        if (incrementBegin < close) {
            const auto firstKind = tokens_[incrementBegin].kind;
            if (firstKind == TokenKind::Identifier && incrementBegin + 1 < close &&
                (tokens_[incrementBegin + 1].kind == TokenKind::Equal ||
                 tokens_[incrementBegin + 1].kind == TokenKind::PlusEqual ||
                 tokens_[incrementBegin + 1].kind == TokenKind::MinusEqual ||
                 tokens_[incrementBegin + 1].kind == TokenKind::StarEqual ||
                 tokens_[incrementBegin + 1].kind == TokenKind::SlashEqual)) {
                if (!lowerAssignment(incrementBegin, close - 1)) {
                    loopTargets_.pop_back();
                    return false;
                }
            } else {
                auto increment = expression(incrementBegin, close);
                if (!increment) { loopTargets_.pop_back(); return false; }
            }
        }
        builder_.emit(Opcode::Branch, {}, {conditionBlock}, {}, statement.location);
        const bool hasBreak = loopTargets_.back().hasBreak;
        loopTargets_.pop_back();

        variables_ = outerVariables;
        mutableSlots_ = outerMutableSlots;
        builder_.setInsertPoint(exitBlock);
        currentBlock_ = exitBlock;
        if (firstSemi + 1 == secondSemi && !hasBreak) {
            builder_.emit(Opcode::Branch, {}, {exitBlock}, {}, statement.location);
            terminated_ = true;
        } else {
            terminated_ = false;
        }
        return true;
    }

    bool lowerForIn(const AstNode& statement, std::size_t variableIndex,
                    std::size_t iterableBegin, std::size_t close) {
        const Token& loopVariable = tokens_[variableIndex];
        if (iterableBegin >= close) {
            report(loopVariable.location, "for-in requires an iterable expression");
            return false;
        }
        auto iterable = expression(iterableBegin, close);
        if (!iterable) return false;
        const bool stringIterable = iterable->value.type.kind == TypeKind::String;
        if (!stringIterable && iterable->value.type.kind != TypeKind::Array) {
            report(tokens_[iterableBegin].location, "IR for-in requires an array or string iterable");
            return false;
        }
        const auto elementType = stringIterable ? std::optional<Type>{Type::stringType()} : typeFromName(iterable->value.type.name);
        if (!elementType || elementType->kind == TypeKind::Any) {
            report(tokens_[iterableBegin].location, "IR for-in requires an array with a known element type");
            return false;
        }

        const auto outerVariables = variables_;
        const auto outerMutableSlots = mutableSlots_;
        Value indexSlot = builder_.emitValue(Opcode::Alloca,
            Type::named(TypeKind::Pointer, "i64"), {}, {}, loopVariable.location);
        Value zero = builder_.emitValue(Opcode::Constant, Type::i64Type(),
            {Constant{Type::i64Type(), std::int64_t{0}}}, {}, loopVariable.location);
        builder_.emit(Opcode::Store, {ValueRef{indexSlot.id}, ValueRef{zero.id}}, {}, {}, loopVariable.location);

        const BlockId conditionBlock = builder_.addBlock("forin.cond");
        const BlockId bodyBlock = builder_.addBlock("forin.body");
        const BlockId incrementBlock = builder_.addBlock("forin.inc");
        const BlockId exitBlock = builder_.addBlock("forin.exit");
        builder_.setInsertPoint(currentBlock_);
        builder_.emit(Opcode::Branch, {}, {conditionBlock}, {}, statement.location);

        builder_.setInsertPoint(conditionBlock);
        currentBlock_ = conditionBlock;
        terminated_ = false;
        Value index = builder_.emitValue(Opcode::Load, Type::i64Type(),
            {ValueRef{indexSlot.id}}, {}, loopVariable.location);
        Value length = builder_.emitValue(Opcode::Length, Type::i64Type(),
            {ValueRef{iterable->value.id}}, {}, loopVariable.location);
        Value condition = builder_.emitValue(Opcode::Less, Type::boolType(),
            {ValueRef{index.id}, ValueRef{length.id}}, {}, loopVariable.location);
        builder_.emit(Opcode::ConditionalBranch, {ValueRef{condition.id}},
            {bodyBlock, exitBlock}, {}, statement.location);

        builder_.setInsertPoint(bodyBlock);
        currentBlock_ = bodyBlock;
        terminated_ = false;
        Value bodyIndex = builder_.emitValue(Opcode::Load, Type::i64Type(),
            {ValueRef{indexSlot.id}}, {}, loopVariable.location);
        Value element = builder_.emitValue(stringIterable ? Opcode::StringGet : Opcode::ArrayGet, *elementType,
            {ValueRef{iterable->value.id}, ValueRef{bodyIndex.id}}, {}, loopVariable.location);
        element.name = loopVariable.lexeme;
        variables_.insert_or_assign(loopVariable.lexeme, element);
        loopTargets_.push_back({incrementBlock, exitBlock, false});
        if (!lowerBlock(statement.children.front(), true)) {
            loopTargets_.pop_back();
            variables_ = outerVariables;
            mutableSlots_ = outerMutableSlots;
            return false;
        }
        loopTargets_.pop_back();
        if (!terminated_) builder_.emit(Opcode::Branch, {}, {incrementBlock}, {}, statement.location);

        builder_.setInsertPoint(incrementBlock);
        currentBlock_ = incrementBlock;
        terminated_ = false;
        Value oldIndex = builder_.emitValue(Opcode::Load, Type::i64Type(),
            {ValueRef{indexSlot.id}}, {}, loopVariable.location);
        Value one = builder_.emitValue(Opcode::Constant, Type::i64Type(),
            {Constant{Type::i64Type(), std::int64_t{1}}}, {}, loopVariable.location);
        Value nextIndex = builder_.emitValue(Opcode::Add, Type::i64Type(),
            {ValueRef{oldIndex.id}, ValueRef{one.id}}, {}, loopVariable.location);
        builder_.emit(Opcode::Store, {ValueRef{indexSlot.id}, ValueRef{nextIndex.id}}, {}, {}, loopVariable.location);
        builder_.emit(Opcode::Branch, {}, {conditionBlock}, {}, statement.location);

        variables_ = outerVariables;
        mutableSlots_ = outerMutableSlots;
        builder_.setInsertPoint(exitBlock);
        currentBlock_ = exitBlock;
        terminated_ = false;
        return true;
    }

    bool lowerLoopControl(const AstNode& statement, bool isContinue) {
        if (loopTargets_.empty()) {
            report(statement.location, isContinue
                ? "'continue' is only valid inside a loop"
                : "'break' is only valid inside a loop");
            return false;
        }
        const auto target = isContinue ? loopTargets_.back().continueTarget
                                       : loopTargets_.back().breakTarget;
        if (!isContinue) loopTargets_.back().hasBreak = true;
        builder_.emit(Opcode::Branch, {}, {target}, {}, statement.location);
        terminated_ = true;
        return true;
    }

    bool lowerLoop(const AstNode& statement) {
        if (statement.children.size() != 1 ||
            statement.children.front().kind != AstNodeKind::Block) {
            report(statement.location, "REV13 loop lowering requires one braced body");
            return false;
        }
        const BlockId bodyBlock = builder_.addBlock("loop.body");
        const BlockId exitBlock = builder_.addBlock("loop.exit");
        builder_.setInsertPoint(currentBlock_);
        builder_.emit(Opcode::Branch, {}, {bodyBlock}, {}, statement.location);

        const auto outerVariables = variables_;
        const auto outerMutableSlots = mutableSlots_;
        loopTargets_.push_back({bodyBlock, exitBlock, false});
        builder_.setInsertPoint(bodyBlock);
        currentBlock_ = bodyBlock;
        terminated_ = false;
        if (!lowerBlock(statement.children.front(), true)) {
            loopTargets_.pop_back();
            return false;
        }
        const bool hasBreak = loopTargets_.back().hasBreak;
        loopTargets_.pop_back();
        if (!terminated_)
            builder_.emit(Opcode::Branch, {}, {bodyBlock}, {}, statement.location);

        variables_ = outerVariables;
        mutableSlots_ = outerMutableSlots;
        builder_.setInsertPoint(exitBlock);
        currentBlock_ = exitBlock;
        if (!hasBreak) {
            // Keep the unreachable exit structurally terminated for the verifier.
            builder_.emit(Opcode::Branch, {}, {exitBlock}, {}, statement.location);
            terminated_ = true;
        } else {
            terminated_ = false;
        }
        return true;
    }

    bool lowerIf(const AstNode& statement) {
        const auto begin = statement.firstToken;
        if (begin + 1 > statement.lastToken || tokens_[begin + 1].kind != TokenKind::LeftParen) {
            report(statement.location, "malformed if condition in AST");
            return false;
        }
        std::size_t close = begin + 2;
        unsigned depth = 1;
        for (; close <= statement.lastToken; ++close) {
            if (tokens_[close].kind == TokenKind::LeftParen) ++depth;
            else if (tokens_[close].kind == TokenKind::RightParen && --depth == 0) break;
        }
        if (close > statement.lastToken || close == begin + 2) {
            report(statement.location, "if condition is missing or has unmatched parentheses");
            return false;
        }
        if (statement.children.empty() || statement.children.size() > 2) {
            report(statement.location, "if AST must contain a then block and at most one else block");
            return false;
        }
        auto condition = expression(begin + 2, close);
        if (!condition) return false;
        if (condition->value.type.kind != TypeKind::Bool) {
            report(tokens_[begin].location, "if condition must have bool type");
            return false;
        }
        const bool hasElse = statement.children.size() == 2;
        if (hasElse && close + 1 <= statement.lastToken &&
            tokens_[close + 1].kind != TokenKind::LeftBrace) {
            report(tokens_[close + 1].location, "current IR lowering currently requires braced if/else blocks");
            return false;
        }
        const bool bothReturn = hasElse && blockAlwaysTerminates(statement.children[0]) &&
                                blockAlwaysTerminates(statement.children[1]);
        const BlockId thenBlock = builder_.addBlock("if.then");
        const BlockId elseBlock = hasElse ? builder_.addBlock("if.else") : 0;
        const BlockId mergeBlock = bothReturn ? 0 : builder_.addBlock("if.merge");
        builder_.setInsertPoint(currentBlock_);
        if (hasElse) {
            builder_.emit(Opcode::ConditionalBranch, {ValueRef{condition->value.id}},
                          {thenBlock, elseBlock}, {}, tokens_[begin].location);
        } else {
            builder_.emit(Opcode::ConditionalBranch, {ValueRef{condition->value.id}},
                          {thenBlock, mergeBlock}, {}, tokens_[begin].location);
        }

        auto outerVariables = variables_;
        auto outerMutableSlots = mutableSlots_;
        builder_.setInsertPoint(thenBlock);
        currentBlock_ = thenBlock;
        terminated_ = false;
        if (!lowerBlock(statement.children[0], true)) return false;
        const bool thenTerminates = terminated_;
        if (!thenTerminates) {
            builder_.emit(Opcode::Branch, {}, {mergeBlock}, {}, statement.children[0].location);
        }

        bool elseTerminates = false;
        if (hasElse) {
            variables_ = outerVariables;
            mutableSlots_ = outerMutableSlots;
            builder_.setInsertPoint(elseBlock);
            currentBlock_ = elseBlock;
            terminated_ = false;
            if (!lowerBlock(statement.children[1], true)) return false;
            elseTerminates = terminated_;
            if (!elseTerminates) {
                builder_.emit(Opcode::Branch, {}, {mergeBlock}, {}, statement.children[1].location);
            }
        }
        variables_ = std::move(outerVariables);
        mutableSlots_ = std::move(outerMutableSlots);

        if (bothReturn && thenTerminates && elseTerminates) {
            terminated_ = true;
            return true;
        }
        builder_.setInsertPoint(mergeBlock);
        currentBlock_ = mergeBlock;
        terminated_ = false;
        return true;
    }

    bool lowerAssignment(std::size_t begin, std::size_t end) {
        const Token& name = tokens_[begin];
        if (begin + 3 <= end && tokens_[begin + 1].kind == TokenKind::Dot &&
            tokens_[begin + 2].kind == TokenKind::Identifier && tokens_[begin + 3].kind == TokenKind::Equal) {
            std::optional<Value> object;
            if (const auto found = variables_.find(name.lexeme); found != variables_.end()) object = found->second;
            else if (const auto found = mutableSlots_.find(name.lexeme); found != mutableSlots_.end()) {
                const auto storedType = typeFromName(found->second.type.name);
                if (!storedType) { report(name.location, "unsupported mutable struct storage type"); return false; }
                object = builder_.emitValue(Opcode::Load, *storedType, {ValueRef{found->second.id}}, {}, name.location);
            }
            if (!object || object->type.kind != TypeKind::Struct) {
                report(name.location, "field assignment target must be a struct variable"); return false;
            }
            const auto definition = structDefinitions_.find(object->type.name);
            if (definition == structDefinitions_.end()) { report(name.location, "unknown struct type in field assignment"); return false; }
            const std::string fieldName = tokens_[begin + 2].lexeme;
            const auto field = std::find_if(definition->second.fields.begin(), definition->second.fields.end(), [&](const StructFieldDefinition& item) { return item.name == fieldName; });
            if (field == definition->second.fields.end()) { report(tokens_[begin + 2].location, "unknown struct field '" + fieldName + "'"); return false; }
            const std::size_t exprEnd = tokens_[end].kind == TokenKind::Semicolon ? end : end + 1;
            auto value = expression(begin + 4, exprEnd);
            if (!value) return false;
            if (!compatibleType(field->type, value->value.type)) { report(name.location, "assigned value type does not match struct field"); return false; }
            builder_.emit(Opcode::FieldSet, {ValueRef{object->id}, Constant{Type::stringType(), fieldName}, ValueRef{value->value.id}}, {}, {}, name.location);
            return true;
        }
        if (begin + 1 <= end && tokens_[begin + 1].kind == TokenKind::LeftBracket) {
            std::size_t close = begin + 2;
            unsigned depth = 1;
            for (; close <= end; ++close) {
                if (tokens_[close].kind == TokenKind::LeftBracket) ++depth;
                else if (tokens_[close].kind == TokenKind::RightBracket && --depth == 0) break;
            }
            if (close > end || close + 1 > end || tokens_[close + 1].kind != TokenKind::Equal) {
                report(name.location, "array assignment requires target[index] = value");
                return false;
            }
            std::optional<Value> arrayValue;
            if (const auto found = variables_.find(name.lexeme); found != variables_.end()) arrayValue = found->second;
            else if (const auto found = mutableSlots_.find(name.lexeme); found != mutableSlots_.end()) {
                const auto storedType = typeFromName(found->second.type.name);
                if (!storedType) { report(name.location, "unsupported mutable array storage type"); return false; }
                arrayValue = builder_.emitValue(Opcode::Load, *storedType,
                    {ValueRef{found->second.id}}, {}, name.location);
            }
            if (!arrayValue || arrayValue->type.kind != TypeKind::Array) {
                report(name.location, "array assignment target must be an array variable");
                return false;
            }
            auto index = expression(begin + 2, close);
            if (!index || index->value.type.kind != TypeKind::I64) {
                report(name.location, "array assignment index must be int");
                return false;
            }
            const std::size_t exprEnd = tokens_[end].kind == TokenKind::Semicolon ? end : end + 1;
            auto value = expression(close + 2, exprEnd);
            if (!value) return false;
            if (!arrayValue->type.name.empty() && arrayValue->type.name != "any" &&
                typeName(value->value.type) != arrayValue->type.name) {
                report(name.location, "assigned array element has the wrong type");
                return false;
            }
            builder_.emit(Opcode::ArraySet,
                {ValueRef{arrayValue->id}, ValueRef{index->value.id}, ValueRef{value->value.id}}, {}, {}, name.location);
            return true;
        }
        const auto slot = mutableSlots_.find(name.lexeme);
        if (slot == mutableSlots_.end()) {
            report(name.location, "assignment target '" + name.lexeme + "' is not a mutable local variable");
            return false;
        }
        const TokenKind operation = tokens_[begin + 1].kind;
        const std::size_t exprEnd = tokens_[end].kind == TokenKind::Semicolon ? end : end + 1;
        auto value = expression(begin + 2, exprEnd);
        if (!value) return false;
        const std::string expectedType = slot->second.type.name;
        if (typeName(value->value.type) != expectedType) {
            report(name.location, "assigned value type does not match mutable variable type");
            return false;
        }
        Value stored = value->value;
        if (operation != TokenKind::Equal) {
            auto current = builder_.emitValue(Opcode::Load, value->value.type,
                {ValueRef{slot->second.id}}, {}, name.location);
            Opcode opcode = Opcode::Add;
            if (operation == TokenKind::MinusEqual) opcode = Opcode::Subtract;
            else if (operation == TokenKind::StarEqual) opcode = Opcode::Multiply;
            else if (operation == TokenKind::SlashEqual) opcode = Opcode::Divide;
            const bool numeric = current.type.kind == TypeKind::I64 || current.type.kind == TypeKind::F64;
            const bool stringAppend = operation == TokenKind::PlusEqual && current.type.kind == TypeKind::String;
            if (!numeric && !stringAppend) {
                report(name.location, "compound assignment requires numeric operands (or string '+=')");
                return false;
            }
            stored = builder_.emitValue(opcode, current.type,
                {ValueRef{current.id}, ValueRef{value->value.id}}, {}, name.location);
        }
        builder_.emit(Opcode::Store, {ValueRef{slot->second.id}, ValueRef{stored.id}}, {}, {}, name.location);
        return true;
    }

    bool lowerCallStatement(std::size_t begin, std::size_t end) {
        const std::size_t exprEnd = tokens_[end].kind == TokenKind::Semicolon ? end : end + 1;
        auto result = expression(begin, exprEnd);
        return result.has_value();
    }

    bool lowerReturn(std::size_t begin, std::size_t end) {
        std::size_t exprBegin = begin + 1;
        const std::size_t exprEnd = tokens_[end].kind == TokenKind::Semicolon ? end : end + 1;
        if (exprBegin == exprEnd) {
            if (returnType_.kind != TypeKind::Void) {
                report(tokens_[begin].location, "non-void function must return a value");
                return false;
            }
            builder_.emit(Opcode::Return, {}, {}, {}, tokens_[begin].location);
        } else {
            if (returnType_.kind == TypeKind::Void) {
                report(tokens_[begin].location, "void function cannot return a value");
                return false;
            }
            auto value = expression(exprBegin, exprEnd);
            if (!value) return false;
            if (!compatibleType(returnType_, value->value.type)) {
                report(tokens_[begin].location, "return value type does not match function return type");
                return false;
            }
            builder_.emit(Opcode::Return, {ValueRef{value->value.id}}, {}, {}, tokens_[begin].location);
        }
        terminated_ = true;
        return true;
    }

    int precedence(TokenKind kind) const {
        switch (kind) {
        case TokenKind::OrOr: return 1;
        case TokenKind::AndAnd: return 2;
        case TokenKind::EqualEqual: case TokenKind::BangEqual: return 3;
        case TokenKind::Less: case TokenKind::LessEqual: case TokenKind::Greater: case TokenKind::GreaterEqual: return 4;
        case TokenKind::Plus: case TokenKind::Minus: return 5;
        case TokenKind::Star: case TokenKind::Slash: case TokenKind::Percent: return 6;
        default: return 0;
        }
    }

    std::optional<ExprValue> expression(std::size_t begin, std::size_t end) {
        std::size_t cursor = begin;
        auto value = parseBinary(cursor, end, 1);
        if (!value) return std::nullopt;
        if (cursor != end) {
            report(tokens_[cursor].location, "expression contains syntax not supported by current IR lowering");
            return std::nullopt;
        }
        return value;
    }

    std::optional<ExprValue> parseBinary(std::size_t& cursor, std::size_t end, int minPrecedence) {
        auto left = parseUnary(cursor, end);
        if (!left) return std::nullopt;
        while (cursor < end) {
            const auto op = tokens_[cursor].kind;
            const int prec = precedence(op);
            if (prec < minPrecedence || prec == 0) break;
            const Token operation = tokens_[cursor++];
            if (op == TokenKind::AndAnd || op == TokenKind::OrOr) {
                if (left->value.type.kind != TypeKind::Bool) {
                    report(operation.location, "logical operators require bool operands");
                    return std::nullopt;
                }
                const BlockId originBlock = currentBlock_;
                Value slot = builder_.emitValue(Opcode::Alloca,
                    Type::named(TypeKind::Pointer, "bool"), {}, {}, operation.location);
                const BlockId rhsBlock = builder_.addBlock("logic.rhs");
                const BlockId shortBlock = builder_.addBlock("logic.short");
                const BlockId mergeBlock = builder_.addBlock("logic.merge");
                builder_.setInsertPoint(originBlock);
                if (op == TokenKind::AndAnd) {
                    builder_.emit(Opcode::ConditionalBranch, {ValueRef{left->value.id}},
                                  {rhsBlock, shortBlock}, {}, operation.location);
                } else {
                    builder_.emit(Opcode::ConditionalBranch, {ValueRef{left->value.id}},
                                  {shortBlock, rhsBlock}, {}, operation.location);
                }

                builder_.setInsertPoint(shortBlock);
                const bool shortValue = op == TokenKind::OrOr;
                auto constant = builder_.emitValue(Opcode::Constant, Type::boolType(),
                    {Constant{Type::boolType(), shortValue}}, {}, operation.location);
                builder_.emit(Opcode::Store, {ValueRef{slot.id}, ValueRef{constant.id}}, {}, {}, operation.location);
                builder_.emit(Opcode::Branch, {}, {mergeBlock}, {}, operation.location);

                builder_.setInsertPoint(rhsBlock);
                currentBlock_ = rhsBlock;
                auto right = parseBinary(cursor, end, prec + 1);
                if (!right) return std::nullopt;
                if (right->value.type.kind != TypeKind::Bool) {
                    report(operation.location, "logical operators require bool operands");
                    return std::nullopt;
                }
                builder_.emit(Opcode::Store, {ValueRef{slot.id}, ValueRef{right->value.id}}, {}, {}, operation.location);
                builder_.emit(Opcode::Branch, {}, {mergeBlock}, {}, operation.location);

                builder_.setInsertPoint(mergeBlock);
                currentBlock_ = mergeBlock;
                left = ExprValue{builder_.emitValue(Opcode::Load, Type::boolType(),
                    {ValueRef{slot.id}}, {}, operation.location)};
                continue;
            }
            auto right = parseBinary(cursor, end, prec + 1);
            if (!right) return std::nullopt;
            if (left->value.type != right->value.type) {
                report(operation.location, "binary operands must have identical types in current IR lowering");
                return std::nullopt;
            }
            Opcode opcode;
            Type resultType = left->value.type;
            switch (op) {
            case TokenKind::Plus: opcode = Opcode::Add; break;
            case TokenKind::Minus: opcode = Opcode::Subtract; break;
            case TokenKind::Star: opcode = Opcode::Multiply; break;
            case TokenKind::Slash: opcode = Opcode::Divide; break;
            case TokenKind::Percent: opcode = Opcode::Modulo; break;
            case TokenKind::EqualEqual: opcode = Opcode::Equal; resultType = Type::boolType(); break;
            case TokenKind::BangEqual: opcode = Opcode::NotEqual; resultType = Type::boolType(); break;
            case TokenKind::Less: opcode = Opcode::Less; resultType = Type::boolType(); break;
            case TokenKind::LessEqual: opcode = Opcode::LessEqual; resultType = Type::boolType(); break;
            case TokenKind::Greater: opcode = Opcode::Greater; resultType = Type::boolType(); break;
            case TokenKind::GreaterEqual: opcode = Opcode::GreaterEqual; resultType = Type::boolType(); break;
            default: return std::nullopt;
            }
            if (op != TokenKind::EqualEqual && op != TokenKind::BangEqual &&
                op != TokenKind::Less && op != TokenKind::LessEqual &&
                op != TokenKind::Greater && op != TokenKind::GreaterEqual &&
                left->value.type.kind != TypeKind::I64 && left->value.type.kind != TypeKind::F64 &&
                !(op == TokenKind::Plus && left->value.type.kind == TypeKind::String)) {
                report(operation.location, "arithmetic operator requires numeric operands (or string '+' )");
                return std::nullopt;
            }
            if (op == TokenKind::Percent && left->value.type.kind != TypeKind::I64) {
                report(operation.location, "'%' requires int operands");
                return std::nullopt;
            }
            const bool ordered = op == TokenKind::Less || op == TokenKind::LessEqual ||
                op == TokenKind::Greater || op == TokenKind::GreaterEqual;
            if (ordered && left->value.type.kind != TypeKind::I64 &&
                left->value.type.kind != TypeKind::F64 && left->value.type.kind != TypeKind::String) {
                report(operation.location, "ordered comparison requires numeric or string operands");
                return std::nullopt;
            }
            Value result = builder_.emitValue(opcode, resultType,
                {ValueRef{left->value.id}, ValueRef{right->value.id}}, {}, operation.location);
            left = ExprValue{result};
        }
        return left;
    }

    std::optional<ExprValue> parseUnary(std::size_t& cursor, std::size_t end) {
        if (cursor < end && tokens_[cursor].kind == TokenKind::Bang) {
            const Token op = tokens_[cursor++];
            auto operand = parseUnary(cursor, end);
            if (!operand) return std::nullopt;
            if (operand->value.type.kind != TypeKind::Bool) {
                report(op.location, "logical '!' requires a bool operand");
                return std::nullopt;
            }
            return ExprValue{builder_.emitValue(Opcode::Not, Type::boolType(),
                {ValueRef{operand->value.id}}, {}, op.location)};
        }
        if (cursor < end && tokens_[cursor].kind == TokenKind::Minus) {
            const Token op = tokens_[cursor++];
            auto operand = parseUnary(cursor, end);
            if (!operand) return std::nullopt;
            if (operand->value.type.kind != TypeKind::I64 && operand->value.type.kind != TypeKind::F64) {
                report(op.location, "unary '-' requires a numeric operand");
                return std::nullopt;
            }
            const Constant zero = operand->value.type.kind == TypeKind::I64
                ? Constant{Type::i64Type(), std::int64_t{0}}
                : Constant{Type::f64Type(), 0.0};
            Value zeroValue = builder_.emitValue(Opcode::Constant, operand->value.type, {zero}, {}, op.location);
            Value result = builder_.emitValue(Opcode::Subtract, operand->value.type,
                {ValueRef{zeroValue.id}, ValueRef{operand->value.id}}, {}, op.location);
            return ExprValue{result};
        }
        return parsePrimary(cursor, end);
    }

    std::optional<ExprValue> parsePrimary(std::size_t& cursor, std::size_t end) {
        if (cursor >= end) {
            report(function_.location, "expected expression while lowering to IR");
            return std::nullopt;
        }
        const Token token = tokens_[cursor++];
        if (token.kind == TokenKind::LeftParen) {
            auto inner = parseBinary(cursor, end, 1);
            if (!inner || cursor >= end || tokens_[cursor].kind != TokenKind::RightParen) {
                report(token.location, "unmatched parenthesis in expression during IR lowering");
                return std::nullopt;
            }
            ++cursor;
            return inner;
        }
        if (token.kind == TokenKind::LeftBracket) {
            std::vector<Operand> elements;
            std::optional<Type> elementType;
            if (cursor < end && tokens_[cursor].kind == TokenKind::RightBracket) {
                report(token.location, "empty array literal requires an explicit element type; initialize it with at least one typed element");
                return std::nullopt;
            }
            if (cursor < end && tokens_[cursor].kind != TokenKind::RightBracket) {
                while (true) {
                    auto item = parseBinary(cursor, end, 1);
                    if (!item) return std::nullopt;
                    if (!elementType) elementType = item->value.type;
                    else if (*elementType != item->value.type) {
                        report(token.location, "array literal elements must have one consistent type in IR lowering");
                        return std::nullopt;
                    }
                    elements.emplace_back(ValueRef{item->value.id});
                    if (cursor < end && tokens_[cursor].kind == TokenKind::Comma) { ++cursor; continue; }
                    break;
                }
            }
            if (cursor >= end || tokens_[cursor].kind != TokenKind::RightBracket) {
                report(token.location, "array literal is missing closing ']' during IR lowering");
                return std::nullopt;
            }
            ++cursor;
            const std::string itemName = elementType ? typeName(*elementType) : "any";
            return ExprValue{builder_.emitValue(Opcode::ArrayCreate, Type::arrayType(itemName),
                std::move(elements), {}, token.location)};
        }
        if (token.kind == TokenKind::Identifier) {
            // Qualified OG calls are lowered directly to typed native graphics IR opcodes.
            // They do not become generic external calls or dynamically resolved host symbols.
            std::string qualifiedName=token.lexeme;
            std::size_t qualifiedEnd=cursor;
            while(qualifiedEnd+1<end && tokens_[qualifiedEnd].kind==TokenKind::Dot &&
                  tokens_[qualifiedEnd+1].kind==TokenKind::Identifier) {
                qualifiedName += "." + tokens_[qualifiedEnd+1].lexeme;
                qualifiedEnd += 2;
            }
            if(qualifiedEnd<end && tokens_[qualifiedEnd].kind==TokenKind::LeftParen) {
                if(const auto signature=graphicsCallSignature(qualifiedName)) {
                    cursor=qualifiedEnd+1;
                    std::vector<Operand> arguments;
                    std::vector<Type> actualTypes;
                    if(cursor<end && tokens_[cursor].kind!=TokenKind::RightParen) {
                        while(true) {
                            auto argument=parseBinary(cursor,end,1);
                            if(!argument) return std::nullopt;
                            arguments.emplace_back(ValueRef{argument->value.id});
                            actualTypes.push_back(argument->value.type);
                            if(cursor<end && tokens_[cursor].kind==TokenKind::Comma) { ++cursor; continue; }
                            break;
                        }
                    }
                    if(cursor>=end || tokens_[cursor].kind!=TokenKind::RightParen) {
                        report(token.location,"unterminated native graphics argument list"); return std::nullopt;
                    }
                    ++cursor;
                    if(actualTypes.size()!=signature->parameters.size()) {
                        report(token.location,qualifiedName+" expects "+std::to_string(signature->parameters.size())+" arguments");
                        return std::nullopt;
                    }
                    for(std::size_t a=0;a<actualTypes.size();++a) {
                        const auto expected=signature->parameters[a];
                        const bool valid=expected.kind==TypeKind::Any
                            ? (actualTypes[a].kind==TypeKind::I64 || actualTypes[a].kind==TypeKind::F64)
                            : actualTypes[a]==expected;
                        if(!valid) {
                            report(token.location,"argument "+std::to_string(a+1)+" has the wrong type for "+qualifiedName);
                            return std::nullopt;
                        }
                    }
                    return ExprValue{builder_.emitValue(signature->opcode,signature->result,
                        std::move(arguments),qualifiedName,token.location)};
                }
            }
            if (const auto enumDef = enumDefinitions_.find(token.lexeme); enumDef != enumDefinitions_.end() &&
                cursor + 1 < end && tokens_[cursor].kind == TokenKind::Dot && tokens_[cursor + 1].kind == TokenKind::Identifier) {
                const std::string variant = tokens_[cursor + 1].lexeme;
                if (std::find(enumDef->second.variants.begin(), enumDef->second.variants.end(), variant) == enumDef->second.variants.end()) {
                    report(tokens_[cursor + 1].location, "unknown enum variant '" + variant + "'");
                    return std::nullopt;
                }
                cursor += 2;
                return ExprValue{builder_.emitValue(Opcode::EnumCreate, Type::named(TypeKind::Enum, token.lexeme), {}, variant, token.location)};
            }
            if (const auto structDef = structDefinitions_.find(token.lexeme); structDef != structDefinitions_.end() &&
                cursor < end && tokens_[cursor].kind == TokenKind::LeftBrace) {
                ++cursor;
                std::unordered_map<std::string, Value> supplied;
                while (cursor < end && tokens_[cursor].kind != TokenKind::RightBrace) {
                    if (tokens_[cursor].kind != TokenKind::Identifier || cursor + 1 >= end || tokens_[cursor + 1].kind != TokenKind::Colon) {
                        report(tokens_[cursor].location, "struct initializer expects field: value entries");
                        return std::nullopt;
                    }
                    const Token fieldToken = tokens_[cursor];
                    cursor += 2;
                    auto fieldValue = parseBinary(cursor, end, 1);
                    if (!fieldValue) return std::nullopt;
                    const auto fieldDef = std::find_if(structDef->second.fields.begin(), structDef->second.fields.end(), [&](const StructFieldDefinition& field) { return field.name == fieldToken.lexeme; });
                    if (fieldDef == structDef->second.fields.end()) {
                        report(fieldToken.location, "unknown struct field '" + fieldToken.lexeme + "'");
                        return std::nullopt;
                    }
                    if (!compatibleType(fieldDef->type, fieldValue->value.type)) {
                        report(fieldToken.location, "initializer type does not match struct field '" + fieldToken.lexeme + "'");
                        return std::nullopt;
                    }
                    // A legacy `array` field is an inference placeholder. Refine it
                    // from the first concrete struct initializer so FieldGet keeps
                    // the element type for indexing and for-in lowering.
                    if (fieldDef->type.kind == TypeKind::Array && fieldDef->type.name == "any" &&
                        fieldValue->value.type.kind == TypeKind::Array &&
                        fieldValue->value.type.name != "any" && !fieldValue->value.type.name.empty()) {
                        fieldDef->type = fieldValue->value.type;
                    }
                    if (!supplied.emplace(fieldToken.lexeme, fieldValue->value).second) {
                        report(fieldToken.location, "duplicate struct field '" + fieldToken.lexeme + "'");
                        return std::nullopt;
                    }
                    if (cursor < end && tokens_[cursor].kind == TokenKind::Comma) { ++cursor; continue; }
                    break;
                }
                if (cursor >= end || tokens_[cursor].kind != TokenKind::RightBrace) {
                    report(token.location, "struct initializer is missing closing '}'");
                    return std::nullopt;
                }
                ++cursor;
                std::vector<Operand> fields;
                fields.reserve(structDef->second.fields.size());
                for (const auto& field : structDef->second.fields) {
                    const auto value = supplied.find(field.name);
                    if (value == supplied.end()) {
                        report(token.location, "missing struct field '" + field.name + "'");
                        return std::nullopt;
                    }
                    fields.emplace_back(ValueRef{value->second.id});
                }
                return ExprValue{builder_.emitValue(Opcode::StructCreate, Type::named(TypeKind::Struct, token.lexeme), std::move(fields), token.lexeme, token.location)};
            }
            if (cursor < end && tokens_[cursor].kind == TokenKind::LeftParen && token.lexeme == "len") {
                ++cursor;
                auto argument = parseBinary(cursor, end, 1);
                if (!argument || cursor >= end || tokens_[cursor].kind != TokenKind::RightParen) {
                    report(token.location, "len expects exactly one argument");
                    return std::nullopt;
                }
                ++cursor;
                if (argument->value.type.kind != TypeKind::Array && argument->value.type.kind != TypeKind::String) {
                    report(token.location, "len expects an array or string");
                    return std::nullopt;
                }
                return ExprValue{builder_.emitValue(Opcode::Length, Type::i64Type(),
                    {ValueRef{argument->value.id}}, {}, token.location)};
            }
            if (qualifiedEnd < end && tokens_[qualifiedEnd].kind == TokenKind::LeftParen &&
                (qualifiedName.rfind("orbit.profiler.",0)==0 || qualifiedName.rfind("orbit.resources.",0)==0)) {
                cursor=qualifiedEnd+1; std::vector<Value> args;
                if(cursor<end&&tokens_[cursor].kind!=TokenKind::RightParen){while(true){auto v=parseBinary(cursor,end,1);if(!v)return std::nullopt;args.push_back(v->value);if(cursor<end&&tokens_[cursor].kind==TokenKind::Comma){++cursor;continue;}break;}}
                if(cursor>=end||tokens_[cursor].kind!=TokenKind::RightParen){report(token.location,"unterminated ORBIT diagnostic API call");return std::nullopt;}++cursor;
                const bool profiler=qualifiedName.rfind("orbit.profiler.",0)==0;const auto method=qualifiedName.substr(profiler?15:16);
                std::size_t arity=0;Type result=Type::i64Type();
                if(profiler){if(method!="statements"&&method!="function_calls"&&method!="loop_iterations"&&method!="max_call_depth"&&method!="elapsed_ms"&&method!="reset"&&method!="report"){report(token.location,"unknown ORBIT profiler method '"+method+"'");return std::nullopt;}}
                else if(method=="set_warning_limit"){arity=1;result=Type::boolType();if(args.size()==1&&args[0].type.kind!=TypeKind::I64){report(token.location,"resource warning limit must be an integer");return std::nullopt;}}
                else if(method!="asset_count"&&method!="instance_count"&&method!="vertex_count"&&method!="triangle_count"&&method!="window_count"&&method!="estimated_bytes"&&method!="warning_limit"&&method!="warning_exceeded"){report(token.location,"unknown ORBIT resource method '"+method+"'");return std::nullopt;}
                if(args.size()!=arity){report(token.location,qualifiedName+" received an incorrect number of arguments");return std::nullopt;}
                std::vector<Operand> ops;for(const auto& a:args)ops.emplace_back(ValueRef{a.id});
                if(!profiler&&(method=="warning_exceeded"))result=Type::boolType();
                return ExprValue{builder_.emitValue(Opcode::IntrinsicCall,result,std::move(ops),qualifiedName,token.location)};
            }
            if (qualifiedEnd < end && tokens_[qualifiedEnd].kind == TokenKind::LeftParen &&
                qualifiedName.rfind("og3d_asset.", 0) == 0) {
                cursor = qualifiedEnd + 1;
                std::vector<Value> args;
                if (cursor < end && tokens_[cursor].kind != TokenKind::RightParen) {
                    while (true) {
                        auto value = parseBinary(cursor, end, 1);
                        if (!value) return std::nullopt;
                        args.push_back(value->value);
                        if (cursor < end && tokens_[cursor].kind == TokenKind::Comma) { ++cursor; continue; }
                        break;
                    }
                }
                if (cursor >= end || tokens_[cursor].kind != TokenKind::RightParen) {
                    report(token.location, "unterminated ORBIT ASSET ENGINE call"); return std::nullopt;
                }
                ++cursor;
                const std::string method = qualifiedName.substr(11);
                const Type i = Type::i64Type(), b = Type::boolType(), st = Type::stringType();
                const Type n{TypeKind::Any, {}};
                std::vector<Type> expected;
                Type result = i;
                if (method == "Create" || method == "AssetCount" || method == "InstanceCount") {
                    expected = {};
                } else if (method == "Clone" || method == "Clear" || method == "VertexCount" || method == "TriangleCount" || method == "Remove" || method == "Unload") {
                    expected = {i};
                } else if (method == "Load") { expected = {st}; }
                else if (method == "Validate") { expected = {st}; result = b; }
                else if (method == "Save") { expected = {i, st}; result = b; }
                else if (method == "SetVertex") { expected = {i, i, n, n, n}; }
                else if (method == "AddVertex" || method == "Spawn") { expected = {i, n, n, n}; }
                else if (method == "AddTriangle" || method == "SetColor") { expected = {i, i, i, i}; }
                else if (method == "SetName") { expected = {i, st}; }
                else if (method == "SetPosition" || method == "SetRotation" || method == "SetScale") { expected = {i, n, n, n}; }
                else if (method == "SetVisible") { expected = {i, b}; }
                else if (method == "Draw") { expected = {i, i}; }
                else { report(token.location, "unknown ORBIT ASSET ENGINE method '" + method + "'"); return std::nullopt; }
                if (args.size() != expected.size()) {
                    report(token.location, qualifiedName + " received " + std::to_string(args.size()) + " arguments; expected " + std::to_string(expected.size()));
                    return std::nullopt;
                }
                std::vector<Operand> operands;
                operands.reserve(args.size());
                for (std::size_t k = 0; k < args.size(); ++k) {
                    const bool numeric = expected[k].kind == TypeKind::Any && (args[k].type.kind == TypeKind::I64 || args[k].type.kind == TypeKind::F64);
                    if (!numeric && !compatibleType(expected[k], args[k].type)) {
                        report(token.location, "argument " + std::to_string(k + 1) + " has the wrong type in " + qualifiedName);
                        return std::nullopt;
                    }
                    operands.emplace_back(ValueRef{args[k].id});
                }
                return ExprValue{builder_.emitValue(Opcode::IntrinsicCall, result, std::move(operands), qualifiedName, token.location)};
            }
            if (cursor < end && tokens_[cursor].kind == TokenKind::LeftParen &&
                (token.lexeme=="array"||token.lexeme=="print"||token.lexeme=="push"||token.lexeme=="pop"||token.lexeme=="set"||token.lexeme=="get"||token.lexeme=="to_string"||token.lexeme=="write_text"||
                 token.lexeme=="sin"||token.lexeme=="cos"||token.lexeme=="tan"||token.lexeme=="asin"||token.lexeme=="acos"||token.lexeme=="atan"||
                 token.lexeme=="log"||token.lexeme=="log10"||token.lexeme=="exp"||token.lexeme=="sqrt"||token.lexeme=="abs"||
                 token.lexeme=="floor"||token.lexeme=="ceil"||token.lexeme=="round"||token.lexeme=="pow"||token.lexeme=="min"||token.lexeme=="max"||
                 token.lexeme=="atan2"||token.lexeme=="hypot"||token.lexeme=="degrees"||token.lexeme=="radians"||token.lexeme=="to_float"||token.lexeme=="to_int"||token.lexeme=="upper"||token.lexeme=="lower"||token.lexeme=="substring"||token.lexeme=="char_at"||token.lexeme=="type_of"||token.lexeme=="is_number"||token.lexeme=="is_string"||token.lexeme=="is_bool"||token.lexeme=="is_empty"||token.lexeme=="is_finite"||token.lexeme=="is_nan"||token.lexeme=="is_infinite"||token.lexeme=="is_even"||token.lexeme=="is_odd"||token.lexeme=="sign"||token.lexeme=="is_ascii"||token.lexeme=="is_alpha"||token.lexeme=="is_digit"||token.lexeme=="is_alnum"||token.lexeme=="is_whitespace"||token.lexeme=="json_escape"||token.lexeme=="json_get_string"||token.lexeme=="olje_parse"||token.lexeme=="olje_valid"||token.lexeme=="olje_stringify"||token.lexeme=="olje_get_string"||token.lexeme=="olje_get_number"||token.lexeme=="olje_get_bool"||token.lexeme=="olje_get_array"||token.lexeme=="olje_get_object"||token.lexeme=="olje_set"||token.lexeme=="olje_remove"||token.lexeme=="http_get"||token.lexeme=="http_post"||token.lexeme=="assert"||token.lexeme=="str"||token.lexeme=="map_range"||token.lexeme=="array_slice"||token.lexeme=="array_concat"||token.lexeme=="array_sort"||token.lexeme=="array_find"||token.lexeme=="array_map"||token.lexeme=="array_filter"||
                 token.lexeme=="len"||token.lexeme=="trim"||token.lexeme=="trim_start"||token.lexeme=="trim_end"||token.lexeme=="reverse"||
                 token.lexeme=="contains"||token.lexeme=="starts_with"||token.lexeme=="ends_with"||token.lexeme=="replace"||token.lexeme=="repeat"||
                 token.lexeme=="index_of"||token.lexeme=="last_index_of"||token.lexeme=="split"||token.lexeme=="join"||token.lexeme=="clear"||
                 token.lexeme=="has_index"||token.lexeme=="array_capacity"||token.lexeme=="array_shrink_to_fit"||token.lexeme=="array_reserve"||
                 token.lexeme=="remove"||token.lexeme=="has"||token.lexeme=="insert"||token.lexeme=="random_int"||token.lexeme=="random_float"||
                 token.lexeme=="clock_ms"||token.lexeme=="current_dir"||token.lexeme=="sleep_ms"||token.lexeme=="file_exists"||token.lexeme=="read_text"||
                 token.lexeme=="append_text"||token.lexeme=="file_size"||token.lexeme=="file_delete"||token.lexeme=="make_dir"||token.lexeme=="is_dir"||
                 token.lexeme=="is_file"||token.lexeme=="list_dir"||token.lexeme=="read_lines"||token.lexeme=="write_lines"||token.lexeme=="path_join"||
                 token.lexeme=="path_absolute"||token.lexeme=="path_normalize"||token.lexeme=="path_filename"||token.lexeme=="path_stem"||
                 token.lexeme=="path_extension"||token.lexeme=="path_parent"||token.lexeme=="path_is_absolute"||token.lexeme=="copy_file"||token.lexeme=="rename_path")) {
                ++cursor; std::vector<Value> args;
                if(cursor<end&&tokens_[cursor].kind!=TokenKind::RightParen) while(true) { auto a=parseBinary(cursor,end,1); if(!a)return std::nullopt; args.push_back(a->value); if(cursor<end&&tokens_[cursor].kind==TokenKind::Comma){++cursor;continue;} break; }
                if(cursor>=end||tokens_[cursor].kind!=TokenKind::RightParen){report(token.location,"unterminated intrinsic argument list");return std::nullopt;} ++cursor;
                std::vector<Operand> ops; for(const auto& a:args) ops.emplace_back(ValueRef{a.id});
                if(token.lexeme=="array") { if(!ops.empty()){report(token.location,"array() expects no arguments in IR lowering");return std::nullopt;} return ExprValue{builder_.emitValue(Opcode::ArrayCreate,Type::arrayType("any"),{}, {},token.location)}; }
                if(token.lexeme=="print") { builder_.emit(Opcode::IntrinsicCall,std::move(ops),{},"print",token.location); return ExprValue{Value{0,Type::voidType(),"print"}}; }
                if(token.lexeme=="to_float"||token.lexeme=="to_int") { if(args.size()!=1){report(token.location,token.lexeme+" expects one argument");return std::nullopt;} auto a=args[0]; if(token.lexeme=="to_float"&&a.type.kind==TypeKind::I64)return ExprValue{builder_.emitValue(Opcode::IntToFloat,Type::f64Type(),std::move(ops),{},token.location)}; if(token.lexeme=="to_float"&&a.type.kind==TypeKind::F64)return ExprValue{a}; if(token.lexeme=="to_int"&&a.type.kind==TypeKind::F64)return ExprValue{builder_.emitValue(Opcode::FloatToInt,Type::i64Type(),std::move(ops),{},token.location)}; if(token.lexeme=="to_int"&&a.type.kind==TypeKind::I64)return ExprValue{a}; if(a.type.kind==TypeKind::String)return ExprValue{builder_.emitValue(Opcode::IntrinsicCall,token.lexeme=="to_int"?Type::i64Type():Type::f64Type(),std::move(ops),token.lexeme,token.location)}; report(token.location,token.lexeme+" expects a number or numeric string");return std::nullopt; }
                if(token.lexeme=="get") {
                    if(args.size()!=2 || args[0].type.kind!=TypeKind::Array || args[1].type.kind!=TypeKind::I64) {
                        report(token.location, "get expects (array, int index)"); return std::nullopt;
                    }
                    const auto elementType = typeFromName(args[0].type.name);
                    if(!elementType || elementType->kind==TypeKind::Any) {
                        report(token.location, "get requires an array with a known element type; use a typed array literal"); return std::nullopt;
                    }
                    return ExprValue{builder_.emitValue(Opcode::ArrayGet, *elementType,
                        {ValueRef{args[0].id}, ValueRef{args[1].id}}, {}, token.location)};
                }
                if(token.lexeme=="to_string") {
                    if(args.size()!=1 || (args[0].type.kind!=TypeKind::I64 && args[0].type.kind!=TypeKind::F64 &&
                        args[0].type.kind!=TypeKind::Bool && args[0].type.kind!=TypeKind::String)) {
                        report(token.location, "to_string expects one scalar argument (int, float, bool, or string)"); return std::nullopt;
                    }
                    if(args[0].type.kind==TypeKind::String) return ExprValue{args[0]};
                    return ExprValue{builder_.emitValue(Opcode::IntrinsicCall, Type::stringType(),
                        std::move(ops), "to_string", token.location)};
                }
                if(token.lexeme=="write_text") {
                    if(args.size()!=2 || args[0].type.kind!=TypeKind::String || args[1].type.kind!=TypeKind::String) {
                        report(token.location, "write_text expects (string path, string contents)"); return std::nullopt;
                    }
                    return ExprValue{builder_.emitValue(Opcode::IntrinsicCall, Type::boolType(),
                        std::move(ops), "write_text", token.location)};
                }
                if(token.lexeme=="push"||token.lexeme=="pop") { const std::size_t count=token.lexeme=="push"?2:1; if(args.size()!=count||args[0].type.kind!=TypeKind::Array){report(token.location,token.lexeme+" expects an array and the correct number of arguments");return std::nullopt;} if(token.lexeme=="push"){if(!args[0].type.name.empty()&&args[0].type.name!="any"&&typeName(args[1].type)!=args[0].type.name){report(token.location,"push value type does not match array element type");return std::nullopt;} return ExprValue{builder_.emitValue(Opcode::IntrinsicCall,Type::i64Type(),std::move(ops),"push",token.location)};} Type result{TypeKind::Any,{}}; if(!args[0].type.name.empty()&&args[0].type.name!="any"){auto elem=typeFromName(args[0].type.name);if(elem)result=*elem;} return ExprValue{builder_.emitValue(Opcode::IntrinsicCall,result,std::move(ops),"pop",token.location)}; }
                if(token.lexeme=="set") { if(args.size()!=3||args[0].type.kind!=TypeKind::Array||args[1].type.kind!=TypeKind::I64){report(token.location,"set expects (array, int index, value)");return std::nullopt;} if(!args[0].type.name.empty()&&args[0].type.name!="any"&&typeName(args[2].type)!=args[0].type.name){report(token.location,"set value type does not match array element type");return std::nullopt;} builder_.emit(Opcode::ArraySet,{ValueRef{args[0].id},ValueRef{args[1].id},ValueRef{args[2].id}},{},{},token.location); return ExprValue{Value{0,Type::voidType(),"set"}}; }
                const std::string& builtinName=token.lexeme;
                const bool parityBuiltin = builtinName=="upper"||builtinName=="lower"||builtinName=="substring"||builtinName=="char_at"||builtinName=="type_of"||builtinName=="olje_valid"||builtinName=="olje_get_bool"||builtinName=="is_number"||builtinName=="is_string"||builtinName=="is_bool"||builtinName=="is_empty"||builtinName=="is_finite"||builtinName=="is_nan"||builtinName=="is_infinite"||builtinName=="is_even"||builtinName=="is_odd"||builtinName=="sign"||builtinName=="is_ascii"||builtinName=="is_alpha"||builtinName=="is_digit"||builtinName=="is_alnum"||builtinName=="is_whitespace"||builtinName=="json_escape"||builtinName=="json_get_string"||builtinName.rfind("olje_",0)==0||builtinName=="http_get"||builtinName=="http_post"||builtinName=="assert"||builtinName=="str"||builtinName=="map_range"||builtinName=="array_slice"||builtinName=="array_concat"||builtinName=="array_sort"||builtinName=="array_find"||builtinName=="array_map"||builtinName=="array_filter"||builtinName=="len"||builtinName=="trim"||builtinName=="trim_start"||builtinName=="trim_end"||builtinName=="reverse"||builtinName=="contains"||builtinName=="starts_with"||builtinName=="ends_with"||builtinName=="replace"||builtinName=="repeat"||builtinName=="index_of"||builtinName=="last_index_of"||builtinName=="split"||builtinName=="join"||builtinName=="clear"||builtinName=="has_index"||builtinName=="array_capacity"||builtinName=="array_shrink_to_fit"||builtinName=="array_reserve"||builtinName=="remove"||builtinName=="has"||builtinName=="insert"||builtinName=="random_int"||builtinName=="random_float"||builtinName=="clock_ms"||builtinName=="current_dir"||builtinName=="sleep_ms"||builtinName=="file_exists"||builtinName=="read_text"||builtinName=="append_text"||builtinName=="file_size"||builtinName=="file_delete"||builtinName=="make_dir"||builtinName=="is_dir"||builtinName=="is_file"||builtinName=="list_dir"||builtinName=="read_lines"||builtinName=="write_lines"||builtinName=="path_join"||builtinName=="path_absolute"||builtinName=="path_normalize"||builtinName=="path_filename"||builtinName=="path_stem"||builtinName=="path_extension"||builtinName=="path_parent"||builtinName=="path_is_absolute"||builtinName=="copy_file"||builtinName=="rename_path";
                if(parityBuiltin) {
                    const std::unordered_map<std::string,std::size_t> arities={{"clock_ms",0},{"upper",1},{"lower",1},{"type_of",1},{"is_number",1},{"is_string",1},{"is_bool",1},{"is_empty",1},{"is_finite",1},{"is_nan",1},{"is_infinite",1},{"is_even",1},{"is_odd",1},{"sign",1},{"is_ascii",1},{"is_alpha",1},{"is_digit",1},{"is_alnum",1},{"is_whitespace",1},{"json_escape",1},{"str",1},{"substring",3},{"char_at",2},{"json_get_string",2},{"olje_parse",1},{"olje_valid",1},{"olje_stringify",1},{"olje_get_string",2},{"olje_get_number",2},{"olje_get_bool",2},{"olje_get_array",2},{"olje_get_object",2},{"olje_set",3},{"olje_remove",2},{"http_get",1},{"http_post",2},{"assert",2},{"map_range",5},{"array_slice",3},{"array_concat",2},{"array_sort",1},{"array_find",2},{"array_map",2},{"array_filter",2},{"current_dir",0},{"trim",1},{"trim_start",1},{"trim_end",1},{"reverse",1},{"len",1},{"clear",1},{"array_capacity",1},{"array_shrink_to_fit",1},{"file_exists",1},{"read_text",1},{"file_size",1},{"file_delete",1},{"make_dir",1},{"is_dir",1},{"is_file",1},{"list_dir",1},{"read_lines",1},{"path_absolute",1},{"path_normalize",1},{"path_filename",1},{"path_stem",1},{"path_extension",1},{"path_parent",1},{"path_is_absolute",1},{"sleep_ms",1},{"contains",2},{"starts_with",2},{"ends_with",2},{"index_of",2},{"last_index_of",2},{"repeat",2},{"split",2},{"join",2},{"has_index",2},{"array_reserve",2},{"remove",2},{"has",2},{"random_int",2},{"random_float",2},{"file_exists",1},{"append_text",2},{"write_lines",2},{"path_join",2},{"copy_file",2},{"rename_path",2},{"replace",3},{"insert",3}};
                    const auto expected=arities.find(builtinName); if(expected==arities.end()||args.size()!=expected->second){report(token.location,builtinName+" received an unsupported number of arguments");return std::nullopt;}
                    Type result=Type::voidType();
                    if(builtinName=="sign"||builtinName=="array_find"||builtinName=="len"||builtinName=="index_of"||builtinName=="last_index_of"||builtinName=="array_capacity"||builtinName=="array_shrink_to_fit"||builtinName=="array_reserve"||builtinName=="clear"||builtinName=="insert"||builtinName=="file_size"||builtinName=="sleep_ms"||builtinName=="clock_ms"||builtinName=="remove") result=Type::i64Type();
                    else if(builtinName=="upper"||builtinName=="lower"||builtinName=="substring"||builtinName=="char_at"||builtinName=="type_of"||builtinName=="json_escape"||builtinName=="json_get_string"||builtinName=="olje_parse"||builtinName=="olje_stringify"||builtinName=="olje_get_string"||builtinName=="olje_get_array"||builtinName=="olje_get_object"||builtinName=="olje_set"||builtinName=="olje_remove"||builtinName=="http_get"||builtinName=="http_post"||builtinName=="str"||builtinName=="trim"||builtinName=="trim_start"||builtinName=="trim_end"||builtinName=="reverse"||builtinName=="replace"||builtinName=="repeat"||builtinName=="join"||builtinName=="path_join"||builtinName=="path_absolute"||builtinName=="path_normalize"||builtinName=="path_filename"||builtinName=="path_stem"||builtinName=="path_extension"||builtinName=="path_parent"||builtinName=="current_dir"||builtinName=="read_text") result=Type::stringType();
                    else if(builtinName=="split"||builtinName=="list_dir"||builtinName=="read_lines") result=Type::arrayType("string");
                    else if(builtinName=="random_float"||builtinName=="map_range"||builtinName=="to_float"||builtinName=="olje_get_number") result=Type::f64Type();
                    else if(builtinName=="olje_valid"||builtinName=="olje_get_bool"||builtinName=="is_number"||builtinName=="is_string"||builtinName=="is_bool"||builtinName=="is_empty"||builtinName=="is_finite"||builtinName=="is_nan"||builtinName=="is_infinite"||builtinName=="is_even"||builtinName=="is_odd"||builtinName=="is_ascii"||builtinName=="is_alpha"||builtinName=="is_digit"||builtinName=="is_alnum"||builtinName=="is_whitespace"||builtinName=="assert"||builtinName=="contains"||builtinName=="starts_with"||builtinName=="ends_with"||builtinName=="has_index"||builtinName=="has"||builtinName=="file_exists"||builtinName=="file_delete"||builtinName=="make_dir"||builtinName=="is_dir"||builtinName=="is_file"||builtinName=="path_is_absolute"||builtinName=="copy_file"||builtinName=="rename_path"||builtinName=="write_lines"||builtinName=="append_text") result=Type::boolType();
                    if(builtinName=="reverse"&&!args.empty()) result=args[0].type;
                    if((builtinName=="array_slice"||builtinName=="array_concat"||builtinName=="array_sort"||builtinName=="array_filter")&&!args.empty()) result=args[0].type;
                    if(builtinName=="array_map") result=Type::arrayType("any");
                    if(builtinName=="to_int") result=Type::i64Type();
                    if(builtinName=="remove"&&!args.empty()){auto element=typeFromName(args[0].type.name);result=element?*element:Type{TypeKind::Any,{}};}
                    for(const auto& arg:args) ops[&arg-&args[0]]=ValueRef{arg.id};
                    if(builtinName=="len"&&(args[0].type.kind!=TypeKind::String&&args[0].type.kind!=TypeKind::Array)){report(token.location,"len expects a string or array");return std::nullopt;}
                    if((builtinName=="http_get"||builtinName=="http_post")&&(args[0].type.kind!=TypeKind::String||(builtinName=="http_post"&&args[1].type.kind!=TypeKind::String))){report(token.location,builtinName+" expects URL and optional body strings");return std::nullopt;}
                    if((builtinName=="olje_parse"||builtinName=="olje_valid"||builtinName=="olje_stringify")&&args[0].type.kind!=TypeKind::String){report(token.location,builtinName+" expects JSON text");return std::nullopt;}
                    if((builtinName.rfind("olje_get_",0)==0||builtinName=="olje_remove")&&(args[0].type.kind!=TypeKind::String||args[1].type.kind!=TypeKind::String)){report(token.location,builtinName+" expects JSON text and a string key");return std::nullopt;}
                    if(builtinName=="olje_set"&&(args[0].type.kind!=TypeKind::String||args[1].type.kind!=TypeKind::String||args[2].type.kind!=TypeKind::String)){report(token.location,"olje_set expects JSON text, key and JSON value strings");return std::nullopt;}
                    if((builtinName=="trim"||builtinName=="trim_start"||builtinName=="trim_end"||builtinName=="replace"||builtinName=="repeat"||builtinName=="split"||builtinName=="starts_with"||builtinName=="ends_with")&&args[0].type.kind!=TypeKind::String){report(token.location,builtinName+" expects string input");return std::nullopt;}
                    if((builtinName=="join"||builtinName=="list_dir"||builtinName=="read_lines"||builtinName=="write_lines"||builtinName=="clear"||builtinName=="array_capacity"||builtinName=="array_shrink_to_fit"||builtinName=="array_reserve"||builtinName=="remove"||builtinName=="insert"||builtinName=="has"||builtinName=="has_index")&&args[0].type.kind!=TypeKind::Array&&builtinName!="list_dir"&&builtinName!="read_lines"){report(token.location,builtinName+" expects an array");return std::nullopt;}
                    return ExprValue{builder_.emitValue(Opcode::IntrinsicCall,result,std::move(ops),builtinName,token.location)};
                }
                const bool unary=token.lexeme=="sin"||token.lexeme=="cos"||token.lexeme=="tan"||token.lexeme=="asin"||token.lexeme=="acos"||token.lexeme=="atan"||token.lexeme=="log"||token.lexeme=="log10"||token.lexeme=="exp"||token.lexeme=="sqrt"||token.lexeme=="abs"||token.lexeme=="floor"||token.lexeme=="ceil"||token.lexeme=="round"||token.lexeme=="degrees"||token.lexeme=="radians";
                const bool binary=token.lexeme=="pow"||token.lexeme=="min"||token.lexeme=="max"||token.lexeme=="atan2"||token.lexeme=="hypot";
                if(args.size()!=(unary?1u:2u)||(!unary&&!binary)){report(token.location,"unsupported intrinsic arity");return std::nullopt;}
                for(const auto& a:args) if(a.type.kind!=TypeKind::I64&&a.type.kind!=TypeKind::F64){report(token.location,"math intrinsic arguments must be numeric");return std::nullopt;}
                if(binary&&args[0].type.kind!=args[1].type.kind){report(token.location,"math intrinsic arguments must have matching numeric types");return std::nullopt;}
                Type result=(token.lexeme=="floor"||token.lexeme=="ceil"||token.lexeme=="round")?Type::i64Type():Type::f64Type();
                return ExprValue{builder_.emitValue(Opcode::IntrinsicCall,result,std::move(ops),token.lexeme,token.location)};
            }
            if (cursor < end && tokens_[cursor].kind == TokenKind::LeftParen) {
                const auto signature = signatures_.find(token.lexeme);
                if (signature == signatures_.end()) {
                    report(token.location, "unknown function '" + token.lexeme + "' during IR lowering");
                    return std::nullopt;
                }
                ++cursor; // opening parenthesis
                std::vector<Operand> arguments;
                std::size_t argumentIndex = 0;
                if (cursor < end && tokens_[cursor].kind != TokenKind::RightParen) {
                    while (true) {
                        auto argument = parseBinary(cursor, end, 1);
                        if (!argument) return std::nullopt;
                        if (argumentIndex >= signature->second.parameters.size()) {
                            report(token.location, "too many arguments in call to '" + token.lexeme + "'");
                            return std::nullopt;
                        }
                        if (!compatibleType(signature->second.parameters[argumentIndex], argument->value.type)) {
                            report(token.location, "argument " + std::to_string(argumentIndex + 1) +
                                " has the wrong type in call to '" + token.lexeme + "'");
                            return std::nullopt;
                        }
                        arguments.emplace_back(ValueRef{argument->value.id});
                        ++argumentIndex;
                        if (cursor < end && tokens_[cursor].kind == TokenKind::Comma) {
                            ++cursor;
                            continue;
                        }
                        break;
                    }
                }
                if (cursor >= end || tokens_[cursor].kind != TokenKind::RightParen) {
                    report(token.location, "unterminated argument list in call to '" + token.lexeme + "'");
                    return std::nullopt;
                }
                ++cursor;
                if (argumentIndex != signature->second.parameters.size()) {
                    report(token.location, "wrong number of arguments in call to '" + token.lexeme + "'");
                    return std::nullopt;
                }
                if (signature->second.returnType.kind == TypeKind::Void) {
                    builder_.emit(Opcode::Call, std::move(arguments), {}, token.lexeme, token.location);
                    return ExprValue{Value{0, Type::voidType(), token.lexeme}};
                }
                return ExprValue{builder_.emitValue(Opcode::Call, signature->second.returnType,
                    std::move(arguments), token.lexeme, token.location)};
            }
            std::optional<Value> baseValue;
            const auto found = variables_.find(token.lexeme);
            if (found != variables_.end()) baseValue = found->second;
            const auto mutableSlot = mutableSlots_.find(token.lexeme);
            if (!baseValue && mutableSlot != mutableSlots_.end()) {
                const auto& pointer = mutableSlot->second;
                const auto valueType = typeFromName(pointer.type.name);
                if (!valueType) {
                    report(token.location, "mutable variable has an unsupported storage type");
                    return std::nullopt;
                }
                baseValue = builder_.emitValue(Opcode::Load, *valueType,
                    {ValueRef{pointer.id}}, {}, token.location);
            }
            if (!baseValue) {
                report(token.location, "unknown local, parameter, or function call '" + token.lexeme + "' during IR lowering");
                return std::nullopt;
            }
            while (cursor < end && tokens_[cursor].kind == TokenKind::LeftBracket) {
                const Token bracket = tokens_[cursor++];
                auto index = parseBinary(cursor, end, 1);
                if (!index || cursor >= end || tokens_[cursor].kind != TokenKind::RightBracket) {
                    report(bracket.location, "array indexing requires a closing ']' ");
                    return std::nullopt;
                }
                ++cursor;
                if (baseValue->type.kind != TypeKind::Array || index->value.type.kind != TypeKind::I64) {
                    report(bracket.location, "array indexing requires an array and an int index");
                    return std::nullopt;
                }
                const auto elementType = typeFromName(baseValue->type.name);
                if (!elementType) {
                    report(bracket.location, "array element type is not known during IR lowering");
                    return std::nullopt;
                }
                baseValue = builder_.emitValue(Opcode::ArrayGet, *elementType,
                    {ValueRef{baseValue->id}, ValueRef{index->value.id}}, {}, bracket.location);
            }
            while (cursor < end && tokens_[cursor].kind == TokenKind::Dot) {
                const Token dot = tokens_[cursor++];
                if (cursor >= end || tokens_[cursor].kind != TokenKind::Identifier || baseValue->type.kind != TypeKind::Struct) {
                    report(dot.location, "field access requires a struct value and a field name");
                    return std::nullopt;
                }
                const Token fieldToken = tokens_[cursor++];
                const auto definition = structDefinitions_.find(baseValue->type.name);
                if (definition == structDefinitions_.end()) {
                    report(dot.location, "field access references an unknown struct type");
                    return std::nullopt;
                }
                const auto field = std::find_if(definition->second.fields.begin(), definition->second.fields.end(), [&](const StructFieldDefinition& item) { return item.name == fieldToken.lexeme; });
                if (field == definition->second.fields.end()) {
                    report(fieldToken.location, "unknown struct field '" + fieldToken.lexeme + "'");
                    return std::nullopt;
                }
                baseValue = builder_.emitValue(Opcode::FieldGet, field->type,
                    {ValueRef{baseValue->id}, Constant{Type::stringType(), fieldToken.lexeme}}, {}, fieldToken.location);
            }
            return ExprValue{*baseValue};
        }
        if (token.kind == TokenKind::String) {
            if (token.lexeme.size() < 2 || token.lexeme.front() != '"' || token.lexeme.back() != '"') {
                report(token.location, "malformed string literal during IR lowering");
                return std::nullopt;
            }
            std::string decoded;
            decoded.reserve(token.lexeme.size() - 2);
            for (std::size_t i = 1; i + 1 < token.lexeme.size(); ++i) {
                char ch = token.lexeme[i];
                if (ch == '\\' && i + 2 < token.lexeme.size()) {
                    const char escaped = token.lexeme[++i];
                    switch (escaped) {
                    case 'n': decoded.push_back('\n'); break;
                    case 'r': decoded.push_back('\r'); break;
                    case 't': decoded.push_back('\t'); break;
                    case '0': decoded.push_back('\0'); break;
                    case '\\': decoded.push_back('\\'); break;
                    case '"': decoded.push_back('"'); break;
                    default: decoded.push_back(escaped); break;
                    }
                } else {
                    decoded.push_back(ch);
                }
            }
            return ExprValue{builder_.emitValue(Opcode::Constant, Type::stringType(),
                {Constant{Type::stringType(), std::move(decoded)}}, {}, token.location)};
        }
        if (token.kind == TokenKind::Integer) {
            std::int64_t number = 0;
            const auto* first = token.lexeme.data();
            const auto* last = first + token.lexeme.size();
            const auto parsed = std::from_chars(first, last, number);
            if (parsed.ec != std::errc{} || parsed.ptr != last) {
                report(token.location, "integer literal is outside the supported i64 range");
                return std::nullopt;
            }
            return ExprValue{builder_.emitValue(Opcode::Constant, Type::i64Type(),
                {Constant{Type::i64Type(), number}}, {}, token.location)};
        }
        if (token.kind == TokenKind::Float) {
            char* parsedEnd = nullptr;
            errno = 0;
            const double number = std::strtod(token.lexeme.c_str(), &parsedEnd);
            if (parsedEnd != token.lexeme.c_str() + token.lexeme.size() || errno == ERANGE ||
                !std::isfinite(number)) {
                report(token.location, "floating-point literal is outside the supported f64 range");
                return std::nullopt;
            }
            return ExprValue{builder_.emitValue(Opcode::Constant, Type::f64Type(),
                {Constant{Type::f64Type(), number}}, {}, token.location)};
        }
        if (token.kind == TokenKind::KwTrue || token.kind == TokenKind::KwFalse) {
            return ExprValue{builder_.emitValue(Opcode::Constant, Type::boolType(),
                {Constant{Type::boolType(), token.kind == TokenKind::KwTrue}}, {}, token.location)};
        }
        report(token.location, "expression form is not supported by current IR lowering");
        return std::nullopt;
    }
};

} // namespace

AstToIRLowering::AstToIRLowering(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics)
    : tokens_(tokens), diagnostics_(diagnostics) {}

bool AstToIRLowering::lower(const AstNode& program, Module& output, std::string moduleName) {
    output = {};
    if (program.kind != AstNodeKind::Program) {
        diagnostics_.report(program.location, "AST-to-IR lowering expects a Program root node");
        return false;
    }
    Builder builder(std::move(moduleName));
    StructDefinitions structDefinitions;
    EnumDefinitions enumDefinitions;
    // Register all names before parsing fields so forward type references work.
    for (const auto& node : program.children) {
        if (node.kind == AstNodeKind::StructDeclaration)
            structDefinitions.emplace(node.name, StructDefinition{node.name, {}});
        else if (node.kind == AstNodeKind::EnumDeclaration)
            enumDefinitions.emplace(node.name, EnumDefinition{node.name, {}});
        else if (node.kind != AstNodeKind::FunctionDeclaration && node.kind != AstNodeKind::ImportDeclaration) {
            diagnostics_.report(node.location, "unsupported top-level AST node during IR lowering");
            return false;
        }
    }
    for (const auto& node : program.children) {
        if (node.kind == AstNodeKind::StructDeclaration) {
            std::size_t i = node.firstToken + 2;
            if (i > node.lastToken || tokens_[i].kind != TokenKind::LeftBrace) {
                diagnostics_.report(node.location, "malformed struct declaration during IR lowering"); return false;
            }
            ++i;
            auto& definition = structDefinitions.at(node.name);
            while (i < node.lastToken && tokens_[i].kind != TokenKind::RightBrace) {
                if (i + 2 >= node.lastToken || tokens_[i].kind != TokenKind::Identifier || tokens_[i + 1].kind != TokenKind::Colon) {
                    diagnostics_.report(tokens_[i].location, "malformed struct field during IR lowering"); return false;
                }
                auto type = sourceType(tokens_[i + 2], structDefinitions, enumDefinitions);
                if (!type || type->kind == TypeKind::Void) {
                    diagnostics_.report(tokens_[i + 2].location, "unsupported struct field type during IR lowering"); return false;
                }
                definition.fields.push_back({tokens_[i].lexeme, *type});
                i += 3;
                if (i < node.lastToken && (tokens_[i].kind == TokenKind::Comma || tokens_[i].kind == TokenKind::Semicolon)) ++i;
            }
        } else if (node.kind == AstNodeKind::EnumDeclaration) {
            std::size_t i = node.firstToken + 2;
            if (i > node.lastToken || tokens_[i].kind != TokenKind::LeftBrace) {
                diagnostics_.report(node.location, "malformed enum declaration during IR lowering"); return false;
            }
            ++i;
            auto& definition = enumDefinitions.at(node.name);
            while (i < node.lastToken && tokens_[i].kind != TokenKind::RightBrace) {
                if (tokens_[i].kind != TokenKind::Identifier) {
                    diagnostics_.report(tokens_[i].location, "malformed enum variant during IR lowering"); return false;
                }
                definition.variants.push_back(tokens_[i++].lexeme);
                if (i < node.lastToken && (tokens_[i].kind == TokenKind::Comma || tokens_[i].kind == TokenKind::Semicolon)) ++i;
            }
        }
    }
    // Pre-infer legacy `array` struct fields from all concrete struct literals
    // before lowering functions. This makes field typing independent of function
    // declaration order (a reader function may appear before main()).
    for (std::size_t i = 0; i + 2 < tokens_.size(); ++i) {
        if (tokens_[i].kind != TokenKind::Identifier || tokens_[i + 1].kind != TokenKind::LeftBrace ||
            (i > 0 && tokens_[i - 1].kind == TokenKind::KwStruct)) continue;
        auto structIt = structDefinitions.find(tokens_[i].lexeme);
        if (structIt == structDefinitions.end()) continue;
        std::size_t cursor = i + 2;
        while (cursor < tokens_.size() && tokens_[cursor].kind != TokenKind::RightBrace) {
            if (tokens_[cursor].kind != TokenKind::Identifier || cursor + 2 >= tokens_.size() ||
                tokens_[cursor + 1].kind != TokenKind::Colon) break;
            const std::string fieldName = tokens_[cursor].lexeme;
            auto fieldIt = std::find_if(structIt->second.fields.begin(), structIt->second.fields.end(),
                [&](const StructFieldDefinition& field) { return field.name == fieldName; });
            cursor += 2;
            if (fieldIt != structIt->second.fields.end() && fieldIt->type.kind == TypeKind::Array &&
                fieldIt->type.name == "any" && tokens_[cursor].kind == TokenKind::LeftBracket &&
                cursor + 1 < tokens_.size()) {
                const auto kind = tokens_[cursor + 1].kind;
                if (kind == TokenKind::Integer) fieldIt->type = Type::arrayType("i64");
                else if (kind == TokenKind::Float) fieldIt->type = Type::arrayType("f64");
                else if (kind == TokenKind::String) fieldIt->type = Type::arrayType("string");
                else if (kind == TokenKind::KwTrue || kind == TokenKind::KwFalse) fieldIt->type = Type::arrayType("bool");
            }
            int parens = 0, brackets = 0, braces = 0;
            while (cursor < tokens_.size()) {
                const auto kind = tokens_[cursor].kind;
                if (kind == TokenKind::Comma && parens == 0 && brackets == 0 && braces == 0) { ++cursor; break; }
                if (kind == TokenKind::RightBrace && parens == 0 && brackets == 0 && braces == 0) break;
                if (kind == TokenKind::LeftParen) ++parens;
                else if (kind == TokenKind::RightParen && parens > 0) --parens;
                else if (kind == TokenKind::LeftBracket) ++brackets;
                else if (kind == TokenKind::RightBracket && brackets > 0) --brackets;
                else if (kind == TokenKind::LeftBrace) ++braces;
                else if (kind == TokenKind::RightBrace && braces > 0) --braces;
                ++cursor;
            }
        }
    }

    FunctionSignatures signatures;
    // Collect every function signature before lowering any body. This enables
    // forward calls and mutual recursion without depending on declaration order.
    for (const auto& node : program.children) {
        if (node.kind != AstNodeKind::FunctionDeclaration) continue;
        if (node.firstToken + 2 >= tokens_.size() || tokens_[node.firstToken].kind != TokenKind::KwFn ||
            tokens_[node.firstToken + 1].kind != TokenKind::Identifier ||
            tokens_[node.firstToken + 2].kind != TokenKind::LeftParen) {
            diagnostics_.report(node.location, "malformed function declaration while collecting IR signatures");
            return false;
        }
        const std::string name = tokens_[node.firstToken + 1].lexeme;
        FunctionSignature signature;
        std::size_t i = node.firstToken + 3;
        while (i <= node.lastToken && tokens_[i].kind != TokenKind::RightParen) {
            if (i + 2 > node.lastToken || tokens_[i].kind != TokenKind::Identifier ||
                tokens_[i + 1].kind != TokenKind::Colon) {
                diagnostics_.report(tokens_[i].location, "malformed parameter while collecting IR signatures");
                return false;
            }
            const auto type = sourceType(tokens_[i + 2], structDefinitions, enumDefinitions);
            if (!type || type->kind == TypeKind::Void) {
                diagnostics_.report(tokens_[i + 2].location, "unsupported parameter type in IR signature");
                return false;
            }
            signature.parameters.push_back(*type);
            i += 3;
            if (i <= node.lastToken && tokens_[i].kind == TokenKind::Comma) ++i;
            else if (i <= node.lastToken && tokens_[i].kind != TokenKind::RightParen) {
                diagnostics_.report(tokens_[i].location, "malformed parameter separator in IR signature");
                return false;
            }
        }
        if (i > node.lastToken || tokens_[i].kind != TokenKind::RightParen) {
            diagnostics_.report(node.location, "unterminated parameter list while collecting IR signatures");
            return false;
        }
        ++i;
        if (i <= node.lastToken && tokens_[i].kind == TokenKind::Arrow) {
            if (i + 1 > node.lastToken) {
                diagnostics_.report(tokens_[i].location, "missing return type in IR signature");
                return false;
            }
            const auto type = sourceType(tokens_[i + 1], structDefinitions, enumDefinitions);
            if (!type) {
                diagnostics_.report(tokens_[i + 1].location, "unsupported return type in IR signature");
                return false;
            }
            signature.returnType = *type;
        }
        if (!signatures.emplace(name, std::move(signature)).second) {
            diagnostics_.report(node.location, "duplicate function name while collecting IR signatures: '" + name + "'");
            return false;
        }
    }
    std::size_t functionCount = 0;
    for (const auto& node : program.children) {
        if (node.kind != AstNodeKind::FunctionDeclaration) continue;
        ++functionCount;
        FunctionLowerer lowerer(tokens_, diagnostics_, builder, node, signatures, structDefinitions, enumDefinitions);
        if (!lowerer.run()) return false;
    }
    if (functionCount == 0) {
        diagnostics_.report(program.location, "program contains no functions to lower");
        return false;
    }
    Module candidate = std::move(builder).finish();
    for (const auto& [name, definition] : structDefinitions) { (void)name; candidate.structTypes.push_back(definition); }
    for (const auto& [name, definition] : enumDefinitions) { (void)name; candidate.enumTypes.push_back(definition); }
    std::sort(candidate.structTypes.begin(), candidate.structTypes.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
    std::sort(candidate.enumTypes.begin(), candidate.enumTypes.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
    std::vector<VerificationError> errors;
    if (!verify(candidate, errors)) {
        for (const auto& error : errors) {
            diagnostics_.report(error.location,
                "IR verification failed in '" + error.function + "' / '" + error.block + "': " + error.message);
        }
        return false;
    }
    output = std::move(candidate);
    return true;
}

} // namespace orbit::ir
