#include "orbit/ir/ir.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <stdexcept>
#include <ostream>
#include <queue>
#include <sstream>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>

namespace orbit::ir {

BasicBlock& Builder::currentBlock() {
    if (!currentFunction_ || !insertBlock_) throw std::logic_error("IRBuilder has no active insertion point");
    auto& blocks = module_.functions[*currentFunction_].blocks;
    const auto it = std::find_if(blocks.begin(), blocks.end(), [&](const BasicBlock& block) {
        return block.id == *insertBlock_;
    });
    if (it == blocks.end()) throw std::logic_error("IRBuilder insertion block no longer exists");
    return *it;
}

Function& Builder::addFunction(std::string name, Type returnType, std::vector<Value> parameters) {
    Function function;
    function.name = std::move(name);
    function.returnType = std::move(returnType);
    function.parameters = std::move(parameters);
    nextValue_ = 0;
    for (const auto& parameter : function.parameters) {
        if (parameter.id == std::numeric_limits<ValueId>::max())
            throw std::overflow_error("IRBuilder parameter value id leaves no room for generated values");
        nextValue_ = std::max(nextValue_, static_cast<ValueId>(parameter.id + 1));
    }
    nextBlock_ = 0;
    module_.functions.push_back(std::move(function));
    currentFunction_ = module_.functions.size() - 1;
    insertBlock_.reset();
    return module_.functions.back();
}

BlockId Builder::addBlock(std::string name) {
    if (!currentFunction_) throw std::logic_error("IRBuilder must add a function before a block");
    if (nextBlock_ == std::numeric_limits<BlockId>::max())
        throw std::overflow_error("IRBuilder exhausted basic block ids");
    const BlockId id = nextBlock_++;
    auto& blocks = module_.functions[*currentFunction_].blocks;
    const std::string baseName = name;
    std::size_t suffix = 1;
    const auto nameTaken = [&](const std::string& candidate) {
        return std::any_of(blocks.begin(), blocks.end(), [&](const BasicBlock& block) {
            return block.name == candidate;
        });
    };
    while (nameTaken(name)) name = baseName + "." + std::to_string(suffix++);
    blocks.push_back({id, std::move(name), {}});
    insertBlock_ = id;
    return id;
}

void Builder::setInsertPoint(BlockId block) {
    if (!currentFunction_) throw std::logic_error("IRBuilder has no active function");
    auto& blocks = module_.functions[*currentFunction_].blocks;
    const auto found = std::find_if(blocks.begin(), blocks.end(), [&](const BasicBlock& candidate) {
        return candidate.id == block;
    });
    if (found == blocks.end()) throw std::logic_error("IRBuilder cannot find requested basic block");
    insertBlock_ = block;
}

Value Builder::emitValue(Opcode opcode, Type resultType, std::vector<Operand> operands,
                         std::string symbol, SourceLocation location) {
    if (nextValue_ == std::numeric_limits<ValueId>::max())
        throw std::overflow_error("IRBuilder exhausted value ids");
    Value result{nextValue_++, std::move(resultType), {}};
    Instruction instruction;
    instruction.opcode = opcode;
    instruction.result = result;
    instruction.operands = std::move(operands);
    instruction.symbol = std::move(symbol);
    instruction.location = std::move(location);
    currentBlock().instructions.push_back(std::move(instruction));
    return result;
}

void Builder::emit(Opcode opcode, std::vector<Operand> operands,
                   std::vector<BlockId> targets, std::string symbol,
                   SourceLocation location) {
    Instruction instruction;
    instruction.opcode = opcode;
    instruction.operands = std::move(operands);
    instruction.targets = std::move(targets);
    instruction.symbol = std::move(symbol);
    instruction.location = std::move(location);
    currentBlock().instructions.push_back(std::move(instruction));
}

Value Builder::emitPhi(Type resultType, std::vector<PhiIncoming> incoming, std::string name, SourceLocation location) {
    if (nextValue_ == std::numeric_limits<ValueId>::max()) throw std::overflow_error("IRBuilder exhausted value ids");
    Value result{nextValue_++, std::move(resultType), std::move(name)};
    Instruction instruction; instruction.opcode = Opcode::Phi; instruction.result = result;
    instruction.incoming = std::move(incoming); instruction.location = std::move(location);
    currentBlock().instructions.push_back(std::move(instruction));
    return result;
}

const char* typeKindName(TypeKind kind) noexcept {
    switch (kind) {
    case TypeKind::Void: return "void";
    case TypeKind::Bool: return "bool";
    case TypeKind::I64: return "i64";
    case TypeKind::F64: return "f64";
    case TypeKind::String: return "string";
    case TypeKind::Array: return "array";
    case TypeKind::Struct: return "struct";
    case TypeKind::Enum: return "enum";
    case TypeKind::Pointer: return "ptr";
    case TypeKind::Any: return "any";
    }
    return "unknown";
}

const char* opcodeName(Opcode opcode) noexcept {
    switch (opcode) {
    case Opcode::Constant: return "const";
    case Opcode::Add: return "add";
    case Opcode::Subtract: return "sub";
    case Opcode::Multiply: return "mul";
    case Opcode::Divide: return "div";
    case Opcode::Modulo: return "mod";
    case Opcode::Not: return "not";
    case Opcode::Equal: return "eq";
    case Opcode::NotEqual: return "ne";
    case Opcode::Less: return "lt";
    case Opcode::LessEqual: return "le";
    case Opcode::Greater: return "gt";
    case Opcode::GreaterEqual: return "ge";
    case Opcode::Alloca: return "alloca";
    case Opcode::Load: return "load";
    case Opcode::Store: return "store";
    case Opcode::Call: return "call";
    case Opcode::ArrayCreate: return "array.create";
    case Opcode::ArrayGet: return "array.get";
    case Opcode::ArraySet: return "array.set";
    case Opcode::Length: return "length";
    case Opcode::StringGet: return "string.get";
    case Opcode::EnumCreate: return "enum.create";
    case Opcode::StructCreate: return "struct.create";
    case Opcode::FieldGet: return "field.get";
    case Opcode::FieldSet: return "field.set";
    case Opcode::Phi: return "phi";
    case Opcode::IntrinsicCall: return "intrinsic.call";
    case Opcode::ExternalCall: return "call.external";
    case Opcode::GraphicsWindowCreate: return "graphics.window.create";
    case Opcode::GraphicsWindowClear: return "graphics.window.clear";
    case Opcode::GraphicsWindowRect: return "graphics.window.rect";
    case Opcode::GraphicsWindowText: return "graphics.window.text";
    case Opcode::GraphicsWindowPresent: return "graphics.window.present";
    case Opcode::GraphicsWindowPoll: return "graphics.window.poll";
    case Opcode::GraphicsWindowClose: return "graphics.window.close";
    case Opcode::GraphicsWindowSetTitle: return "graphics.window.set_title";
    case Opcode::GraphicsWindowSetSize: return "graphics.window.set_size";
    case Opcode::GraphicsWindowDelay: return "graphics.window.delay";
    case Opcode::GraphicsInputKeyDown: return "graphics.input.key_down";
    case Opcode::GraphicsInputKeyPressed: return "graphics.input.key_pressed";
    case Opcode::GraphicsInputText: return "graphics.input.text";
    case Opcode::GraphicsInputMouseX: return "graphics.input.mouse_x";
    case Opcode::GraphicsInputMouseY: return "graphics.input.mouse_y";
    case Opcode::GraphicsInputMouseDown: return "graphics.input.mouse_down";
    case Opcode::GraphicsInputMousePressed: return "graphics.input.mouse_pressed";
    case Opcode::Graphics3DCamera: return "graphics.3d.camera";
    case Opcode::Graphics3DLine: return "graphics.3d.line";
    case Opcode::Graphics3DCube: return "graphics.3d.cube";
    case Opcode::Graphics3DTriangle: return "graphics.3d.triangle";
    case Opcode::Graphics3DSolidCube: return "graphics.3d.solid_cube";
    case Opcode::Graphics3DSetRenderDistance: return "graphics.3d.set_render_distance";
    case Opcode::Graphics3DSetWireframe: return "graphics.3d.set_wireframe";
    case Opcode::Graphics3DSetVsync: return "graphics.3d.set_vsync";
    case Opcode::Graphics3DSetFpsLimit: return "graphics.3d.set_fps_limit";
    case Opcode::IntToFloat: return "int_to_float";
    case Opcode::FloatToInt: return "float_to_int";
    case Opcode::Branch: return "br";
    case Opcode::ConditionalBranch: return "condbr";
    case Opcode::Return: return "ret";
    }
    return "unknown";
}

std::string typeName(const Type& type) {
    const char* base = typeKindName(type.kind);
    if (type.name.empty()) return base;
    if (type.kind == TypeKind::Array) return std::string("array<") + type.name + ">";
    if (type.kind == TypeKind::Struct || type.kind == TypeKind::Enum || type.kind == TypeKind::Pointer)
        return std::string(base) + "<" + type.name + ">";
    return std::string(base) + "<" + type.name + ">";
}

namespace {
bool isTerminator(Opcode opcode) {
    return opcode == Opcode::Branch || opcode == Opcode::ConditionalBranch || opcode == Opcode::Return;
}

void addError(std::vector<VerificationError>& errors, const Function& function,
              const BasicBlock* block, std::size_t index, std::string message,
              const SourceLocation& location = {}) {
    errors.push_back({function.name, block ? block->name : std::string{}, index,
                      std::move(message), location});
}

bool compatibleTypes(const Type& expected, const Type& actual) {
    return expected == actual ||
        (expected.kind == TypeKind::Array && expected.name == "any" && actual.kind == TypeKind::Array);
}

bool knownEncodedTypeName(const std::string& name,
                          const std::unordered_set<std::string>& structNames,
                          const std::unordered_set<std::string>& enumNames) {
    if (name == "void" || name == "bool" || name == "i64" || name == "f64" ||
        name == "string" || name == "any") return true;

    const auto wrappedName = [&](const char* prefix, const auto& knownNames) {
        const std::string start(prefix);
        if (!name.starts_with(start) || name.size() <= start.size() || name.back() != '>')
            return false;
        const auto inner = name.substr(start.size(), name.size() - start.size() - 1);
        return knownNames.contains(inner);
    };
    if (wrappedName("struct<", structNames) || wrappedName("enum<", enumNames)) return true;

    const auto wrappedElement = [&](const char* prefix) -> std::optional<std::string> {
        const std::string start(prefix);
        if (!name.starts_with(start) || name.size() <= start.size() || name.back() != '>')
            return std::nullopt;
        return name.substr(start.size(), name.size() - start.size() - 1);
    };
    if (const auto element = wrappedElement("array<"))
        return knownEncodedTypeName(*element, structNames, enumNames);
    if (const auto pointee = wrappedElement("ptr<"))
        return knownEncodedTypeName(*pointee, structNames, enumNames);
    return false;
}

bool knownType(const Type& type,
               const std::unordered_set<std::string>& structNames,
               const std::unordered_set<std::string>& enumNames) {
    switch (type.kind) {
    case TypeKind::Struct: return structNames.contains(type.name);
    case TypeKind::Enum: return enumNames.contains(type.name);
    case TypeKind::Array:
        return type.name.empty() || type.name == "any" ||
               knownEncodedTypeName(type.name, structNames, enumNames);
    case TypeKind::Pointer:
        return type.name.empty() || knownEncodedTypeName(type.name, structNames, enumNames);
    default: return true;
    }
}

std::optional<Type> typeFromEncodedName(const std::string& name) {
    if (name == "i64") return Type::i64Type();
    if (name == "f64") return Type::f64Type();
    if (name == "bool") return Type::boolType();
    if (name == "string") return Type::stringType();
    if (name == "any") return Type{TypeKind::Any, {}};
    if (name.starts_with("array<") && name.ends_with(">")) return Type::arrayType(name.substr(6, name.size()-7));
    if (name.starts_with("struct<") && name.ends_with(">")) return Type::named(TypeKind::Struct, name.substr(7, name.size()-8));
    if (name.starts_with("enum<") && name.ends_with(">")) return Type::named(TypeKind::Enum, name.substr(5, name.size()-6));
    return std::nullopt;
}

bool constantPayloadMatches(const Constant& constant) {
    switch (constant.type.kind) {
    case TypeKind::I64: return std::holds_alternative<std::int64_t>(constant.value);
    case TypeKind::F64: return std::holds_alternative<double>(constant.value);
    case TypeKind::Bool: return std::holds_alternative<bool>(constant.value);
    case TypeKind::String: return std::holds_alternative<std::string>(constant.value);
    case TypeKind::Any:
        return true;
    default:
        return false;
    }
}

std::optional<Type> operandType(const Operand& operand,
                                const std::unordered_map<ValueId, Type>& values) {
    if (const auto* ref = std::get_if<ValueRef>(&operand)) {
        const auto it = values.find(ref->id);
        if (it == values.end()) return std::nullopt;
        return it->second;
    }
    return std::get<Constant>(operand).type;
}

std::string operandText(const Operand& operand) {
    if (const auto* ref = std::get_if<ValueRef>(&operand)) return "%" + std::to_string(ref->id);
    const auto& constant = std::get<Constant>(operand);
    std::ostringstream out;
    std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, std::string>) out << std::quoted(value);
        else if constexpr (std::is_same_v<T, bool>) out << (value ? "true" : "false");
        else out << value;
    }, constant.value);
    return out.str();
}
}

bool verify(const Module& module, std::vector<VerificationError>& errors) {
    errors.clear();
    std::unordered_set<std::string> declaredTypeNames;
    std::unordered_set<std::string> structTypeNames;
    std::unordered_set<std::string> enumTypeNames;
    for (const auto& structure : module.structTypes) structTypeNames.insert(structure.name);
    for (const auto& enumeration : module.enumTypes) enumTypeNames.insert(enumeration.name);
    for (const auto& structure : module.structTypes) {
        if (structure.name.empty() || !declaredTypeNames.insert(structure.name).second)
            errors.push_back({"<module>", "<types>", 0, "empty or duplicate type definition '" + structure.name + "'", {}});
        std::unordered_set<std::string> fields;
        for (const auto& field : structure.fields) {
            if (field.name.empty() || !fields.insert(field.name).second)
                errors.push_back({"<module>", "<types>", 0, "empty or duplicate field in struct '" + structure.name + "'", {}});
            if (field.type.kind == TypeKind::Void)
                errors.push_back({"<module>", "<types>", 0, "struct field cannot have void type", {}});
            else if (!knownType(field.type, structTypeNames, enumTypeNames))
                errors.push_back({"<module>", "<types>", 0, "struct field '" + field.name + "' references unknown type '" + typeName(field.type) + "'", {}});
        }
    }
    for (const auto& enumeration : module.enumTypes) {
        if (enumeration.name.empty() || !declaredTypeNames.insert(enumeration.name).second)
            errors.push_back({"<module>", "<types>", 0, "empty or duplicate type definition '" + enumeration.name + "'", {}});
        std::unordered_set<std::string> variants;
        for (const auto& variant : enumeration.variants) {
            if (variant.empty() || !variants.insert(variant).second)
                errors.push_back({"<module>", "<types>", 0, "empty or duplicate enum variant in '" + enumeration.name + "'", {}});
        }
    }
    if (!errors.empty()) return false;
    struct CallSignature { Type returnType; std::vector<Type> parameters; };
    std::unordered_map<std::string, CallSignature> externalCallSignatures;
    for (const auto& external : module.externalFunctions) {
        if (external.name.empty() || external.name.find('\0') != std::string::npos)
            errors.push_back({"<module>", "<externals>", 0, "external function name cannot be empty or contain NUL", {}});
        if (external.returnType.kind != TypeKind::Void && !knownType(external.returnType, structTypeNames, enumTypeNames))
            errors.push_back({"<module>", "<externals>", 0, "external function '" + external.name + "' has unknown return type", {}});
        for (const auto& parameter : external.parameters)
            if (parameter.kind == TypeKind::Void || !knownType(parameter, structTypeNames, enumTypeNames))
                errors.push_back({"<module>", "<externals>", 0, "external function '" + external.name + "' has invalid parameter type", {}});
        if (!externalCallSignatures.emplace(external.name, CallSignature{external.returnType, external.parameters}).second)
            errors.push_back({"<module>", "<externals>", 0, "duplicate external function '" + external.name + "'", {}});
    }
    if (!errors.empty()) return false;
    std::unordered_map<std::string, CallSignature> callSignatures;
    for (const auto& function : module.functions) {
        CallSignature signature{function.returnType, {}};
        signature.parameters.reserve(function.parameters.size());
        for (const auto& parameter : function.parameters) signature.parameters.push_back(parameter.type);
        callSignatures.emplace(function.name, std::move(signature));
    }
    std::unordered_set<std::string> functionNames;
    for (const auto& function : module.functions) {
        if (function.name.empty()) addError(errors, function, nullptr, 0, "function name cannot be empty");
        if (!functionNames.insert(function.name).second)
            addError(errors, function, nullptr, 0, "duplicate function '" + function.name + "'");
        if (!knownType(function.returnType, structTypeNames, enumTypeNames))
            addError(errors, function, nullptr, 0, "function return type references unknown type '" + typeName(function.returnType) + "'");
        if (function.blocks.empty()) {
            addError(errors, function, nullptr, 0, "function must contain at least one basic block");
            continue;
        }

        std::unordered_set<BlockId> blockIds;
        std::unordered_set<std::string> blockNames;
        std::unordered_map<BlockId, const BasicBlock*> blocks;
        for (const auto& block : function.blocks) {
            if (!blockIds.insert(block.id).second)
                addError(errors, function, &block, 0, "duplicate basic block id " + std::to_string(block.id));
            if (block.name.empty())
                addError(errors, function, &block, 0, "basic block name cannot be empty");
            else if (!blockNames.insert(block.name).second)
                addError(errors, function, &block, 0, "duplicate basic block name '" + block.name + "'");
            blocks.emplace(block.id, &block);
        }

        std::unordered_map<ValueId, Type> values;
        std::unordered_map<ValueId, std::pair<BlockId, std::size_t>> definitionSites;
        for (const auto& parameter : function.parameters) {
            if (parameter.type.kind == TypeKind::Void)
                addError(errors, function, nullptr, 0, "parameter '%" + parameter.name + "' cannot have void type");
            else if (!knownType(parameter.type, structTypeNames, enumTypeNames))
                addError(errors, function, nullptr, 0, "parameter '%" + parameter.name + "' references unknown type '" + typeName(parameter.type) + "'");
            if (!values.emplace(parameter.id, parameter.type).second)
                addError(errors, function, nullptr, 0, "duplicate value id " + std::to_string(parameter.id));
        }
        for (const auto& block : function.blocks) {
            for (std::size_t i = 0; i < block.instructions.size(); ++i) {
                const auto& instruction = block.instructions[i];
                if (instruction.result) {
                    if (instruction.result->type.kind == TypeKind::Void)
                        addError(errors, function, &block, i, "instruction result cannot have void type", instruction.location);
                    else if (!knownType(instruction.result->type, structTypeNames, enumTypeNames))
                        addError(errors, function, &block, i, "instruction result references unknown type '" + typeName(instruction.result->type) + "'", instruction.location);
                    if (!values.emplace(instruction.result->id, instruction.result->type).second) {
                        addError(errors, function, &block, i, "duplicate value id " + std::to_string(instruction.result->id), instruction.location);
                    } else {
                        definitionSites.emplace(instruction.result->id, std::make_pair(block.id, i));
                    }
                }
            }
        }

        // Compute the reachable control-flow graph and dominators. Without a PHI
        // instruction, a value defined in another block is usable only when its
        // defining block dominates the use block.
        std::unordered_map<BlockId, std::unordered_set<BlockId>> predecessors;
        for (const auto& block : function.blocks) {
            if (block.instructions.empty()) continue;
            const auto& terminator = block.instructions.back();
            if (!isTerminator(terminator.opcode)) continue;
            for (const BlockId target : terminator.targets) {
                if (blocks.contains(target)) predecessors[target].insert(block.id);
            }
        }

        const BlockId entryId = function.blocks.front().id;
        std::unordered_set<BlockId> reachable;
        std::queue<BlockId> pending;
        if (blocks.contains(entryId)) {
            reachable.insert(entryId);
            pending.push(entryId);
        }
        while (!pending.empty()) {
            const BlockId current = pending.front();
            pending.pop();
            const auto* currentBlock = blocks.at(current);
            if (currentBlock->instructions.empty()) continue;
            const auto& terminator = currentBlock->instructions.back();
            if (!isTerminator(terminator.opcode)) continue;
            for (const BlockId target : terminator.targets) {
                if (blocks.contains(target) && reachable.insert(target).second) pending.push(target);
            }
        }

        std::unordered_map<BlockId, std::unordered_set<BlockId>> dominators;
        for (const BlockId id : reachable) {
            if (id == entryId) dominators[id] = {entryId};
            else dominators[id] = reachable;
        }
        bool dominatorsChanged = true;
        while (dominatorsChanged) {
            dominatorsChanged = false;
            for (const BlockId id : reachable) {
                if (id == entryId) continue;
                std::unordered_set<BlockId> next;
                bool firstPredecessor = true;
                for (const BlockId predecessor : predecessors[id]) {
                    if (!reachable.contains(predecessor)) continue;
                    if (firstPredecessor) {
                        next = dominators[predecessor];
                        firstPredecessor = false;
                    } else {
                        for (auto it = next.begin(); it != next.end();) {
                            if (!dominators[predecessor].contains(*it)) it = next.erase(it);
                            else ++it;
                        }
                    }
                }
                if (firstPredecessor) next.clear();
                next.insert(id);
                if (next != dominators[id]) {
                    dominators[id] = std::move(next);
                    dominatorsChanged = true;
                }
            }
        }

        for (const auto& block : function.blocks) {
            if (block.instructions.empty()) {
                addError(errors, function, &block, 0, "basic block is empty and has no terminator");
                continue;
            }
            for (std::size_t i = 0; i < block.instructions.size(); ++i) {
                const auto& instruction = block.instructions[i];
                const bool last = i + 1 == block.instructions.size();
                if (isTerminator(instruction.opcode) && !last)
                    addError(errors, function, &block, i, "instruction appears after a terminator", instruction.location);
                if (last && !isTerminator(instruction.opcode))
                    addError(errors, function, &block, i, "basic block must end with a terminator", instruction.location);

                if (instruction.opcode != Opcode::Phi) for (const auto& operand : instruction.operands) {
                    if (const auto* ref = std::get_if<ValueRef>(&operand)) {
                        if (!values.contains(ref->id)) {
                            addError(errors, function, &block, i, "use of undefined value %" + std::to_string(ref->id), instruction.location);
                        } else if (const auto definition = definitionSites.find(ref->id);
                                   definition != definitionSites.end()) {
                            const BlockId definingBlock = definition->second.first;
                            if (definingBlock == block.id && definition->second.second >= i) {
                                addError(errors, function, &block, i,
                                    "value %" + std::to_string(ref->id) + " is used before its definition", instruction.location);
                            } else if (definingBlock != block.id &&
                                       (!reachable.contains(block.id) ||
                                        !dominators.contains(block.id) ||
                                        !dominators.at(block.id).contains(definingBlock))) {
                                addError(errors, function, &block, i,
                                    "value %" + std::to_string(ref->id) + " is not defined in a block that dominates this use", instruction.location);
                            }
                        }
                    }
                }

                const auto requireResult = [&] {
                    if (!instruction.result) addError(errors, function, &block, i,
                        std::string("'") + opcodeName(instruction.opcode) + "' must produce a result", instruction.location);
                };
                const auto requireNoResult = [&] {
                    if (instruction.result) addError(errors, function, &block, i,
                        std::string("'") + opcodeName(instruction.opcode) + "' cannot produce a result", instruction.location);
                };
                const auto requireOperands = [&](std::size_t count) {
                    if (instruction.operands.size() != count)
                        addError(errors, function, &block, i,
                            std::string("'") + opcodeName(instruction.opcode) + "' expects " + std::to_string(count) + " operand(s)", instruction.location);
                };

                if (!isTerminator(instruction.opcode) && !instruction.targets.empty())
                    addError(errors, function, &block, i, "non-terminator instruction cannot have branch targets", instruction.location);
                if (instruction.opcode != Opcode::Phi && !instruction.incoming.empty())
                    addError(errors, function, &block, i, "only phi instructions may contain incoming edge values", instruction.location);

                switch (instruction.opcode) {
                case Opcode::Constant:
                    requireResult(); requireOperands(1);
                    if (instruction.operands.size() == 1 && instruction.result) {
                        if (!std::holds_alternative<Constant>(instruction.operands.front()))
                            addError(errors, function, &block, i, "constant instruction requires a literal constant operand", instruction.location);
                        const auto actual = operandType(instruction.operands.front(), values);
                        if (actual && *actual != instruction.result->type)
                            addError(errors, function, &block, i, "constant operand type must match its result type", instruction.location);
                        if (const auto* constant = std::get_if<Constant>(&instruction.operands.front());
                            constant && !constantPayloadMatches(*constant))
                            addError(errors, function, &block, i, "constant payload does not match its declared type", instruction.location);
                    }
                    break;
                case Opcode::Not:
                    requireResult(); requireOperands(1);
                    if (instruction.operands.size() == 1 && instruction.result) {
                        const auto operand = operandType(instruction.operands.front(), values);
                        if (operand && operand->kind != TypeKind::Bool)
                            addError(errors, function, &block, i, "logical not operand must have bool type", instruction.location);
                        if (instruction.result->type.kind != TypeKind::Bool)
                            addError(errors, function, &block, i, "logical not result must have bool type", instruction.location);
                    }
                    break;
                case Opcode::Add: case Opcode::Subtract: case Opcode::Multiply:
                case Opcode::Divide: case Opcode::Modulo:
                case Opcode::Equal: case Opcode::NotEqual: case Opcode::Less:
                case Opcode::LessEqual: case Opcode::Greater: case Opcode::GreaterEqual: {
                    requireResult(); requireOperands(2);
                    if (instruction.operands.size() == 2 && instruction.result) {
                        const auto left = operandType(instruction.operands[0], values);
                        const auto right = operandType(instruction.operands[1], values);
                        if (left && right && *left != *right)
                            addError(errors, function, &block, i, "binary operands must have matching types", instruction.location);
                        const bool comparison = instruction.opcode == Opcode::Equal ||
                            instruction.opcode == Opcode::NotEqual || instruction.opcode == Opcode::Less ||
                            instruction.opcode == Opcode::LessEqual || instruction.opcode == Opcode::Greater ||
                            instruction.opcode == Opcode::GreaterEqual;
                        const bool relationalComparison = instruction.opcode == Opcode::Less ||
                            instruction.opcode == Opcode::LessEqual || instruction.opcode == Opcode::Greater ||
                            instruction.opcode == Opcode::GreaterEqual;
                        if (comparison && instruction.result->type.kind != TypeKind::Bool)
                            addError(errors, function, &block, i, "comparison result must have bool type", instruction.location);
                        if (comparison && left && left->kind == TypeKind::Void)
                            addError(errors, function, &block, i, "void values cannot be compared", instruction.location);
                        if (relationalComparison && left && left->kind != TypeKind::I64 &&
                            left->kind != TypeKind::F64 && left->kind != TypeKind::String)
                            addError(errors, function, &block, i, "ordered comparisons require numeric or string operands", instruction.location);
                        if (!comparison && left) {
                            if (instruction.result->type != *left)
                                addError(errors, function, &block, i, "arithmetic result type must match its operands", instruction.location);
                            const bool numeric = left->kind == TypeKind::I64 || left->kind == TypeKind::F64;
                            const bool stringAddition = instruction.opcode == Opcode::Add && left->kind == TypeKind::String;
                            if (!numeric && !stringAddition)
                                addError(errors, function, &block, i, "arithmetic operands must be numeric (only add supports string concatenation)", instruction.location);
                            if (instruction.opcode == Opcode::Modulo && left->kind != TypeKind::I64)
                                addError(errors, function, &block, i, "modulo operands must have i64 type", instruction.location);
                        }
                    }
                    break;
                }
                case Opcode::Alloca:
                    requireResult(); requireOperands(0);
                    if (instruction.result && instruction.result->type.kind != TypeKind::Pointer)
                        addError(errors, function, &block, i, "alloca result must have pointer type", instruction.location);
                    if (instruction.result && instruction.result->type.name.empty())
                        addError(errors, function, &block, i, "alloca pointer type must name its stored value type", instruction.location);
                    break;
                case Opcode::Load:
                    requireResult(); requireOperands(1);
                    if (instruction.operands.size() == 1) {
                        const auto pointer = operandType(instruction.operands.front(), values);
                        if (pointer && pointer->kind != TypeKind::Pointer)
                            addError(errors, function, &block, i, "load operand must have pointer type", instruction.location);
                        else if (pointer && instruction.result && pointer->name != typeName(instruction.result->type))
                            addError(errors, function, &block, i, "load result type does not match pointer element type", instruction.location);
                    }
                    break;
                case Opcode::Store:
                    requireNoResult(); requireOperands(2);
                    if (instruction.operands.size() == 2) {
                        const auto pointer = operandType(instruction.operands[0], values);
                        const auto stored = operandType(instruction.operands[1], values);
                        if (pointer && pointer->kind != TypeKind::Pointer)
                            addError(errors, function, &block, i, "store destination must have pointer type", instruction.location);
                        else if (pointer && stored && pointer->name != typeName(*stored))
                            addError(errors, function, &block, i, "stored value type does not match pointer element type", instruction.location);
                    }
                    break;
                case Opcode::Call: {
                    if (instruction.symbol.empty()) {
                        addError(errors, function, &block, i, "call instruction requires a callee symbol", instruction.location);
                        break;
                    }
                    if (!instruction.targets.empty())
                        addError(errors, function, &block, i, "call instruction cannot have branch targets", instruction.location);
                    const auto callee = callSignatures.find(instruction.symbol);
                    if (callee == callSignatures.end()) {
                        addError(errors, function, &block, i, "call references unknown function '" + instruction.symbol + "'", instruction.location);
                        break;
                    }
                    if (instruction.operands.size() != callee->second.parameters.size()) {
                        addError(errors, function, &block, i, "call argument count does not match callee signature", instruction.location);
                    } else {
                        for (std::size_t argument = 0; argument < instruction.operands.size(); ++argument) {
                            const auto actual = operandType(instruction.operands[argument], values);
                            if (actual && !compatibleTypes(callee->second.parameters[argument], *actual))
                                addError(errors, function, &block, i, "call argument type does not match callee parameter " + std::to_string(argument + 1), instruction.location);
                        }
                    }
                    if (callee->second.returnType.kind == TypeKind::Void) {
                        requireNoResult();
                    } else {
                        requireResult();
                        if (instruction.result && instruction.result->type != callee->second.returnType)
                            addError(errors, function, &block, i, "call result type does not match callee return type", instruction.location);
                    }
                    break;
                }
                case Opcode::ArrayCreate:
                    requireResult();
                    if (instruction.result && instruction.result->type.kind != TypeKind::Array)
                        addError(errors, function, &block, i, "array.create result must have array type", instruction.location);
                    if (instruction.result && instruction.result->type.kind == TypeKind::Array &&
                        !instruction.result->type.name.empty() && instruction.result->type.name != "any") {
                        for (const auto& operand : instruction.operands) {
                            const auto actual = operandType(operand, values);
                            if (actual && typeName(*actual) != instruction.result->type.name)
                                addError(errors, function, &block, i, "array element type does not match array element type", instruction.location);
                        }
                    }
                    break;
                case Opcode::ArrayGet:
                    requireResult(); requireOperands(2);
                    if (instruction.operands.size() == 2) {
                        const auto array = operandType(instruction.operands[0], values);
                        const auto index = operandType(instruction.operands[1], values);
                        if (array && array->kind != TypeKind::Array)
                            addError(errors, function, &block, i, "array.get first operand must be an array", instruction.location);
                        if (index && index->kind != TypeKind::I64)
                            addError(errors, function, &block, i, "array.get index must be i64", instruction.location);
                        if (array && array->kind == TypeKind::Array && instruction.result &&
                            !array->name.empty() && array->name != "any" && typeName(instruction.result->type) != array->name)
                            addError(errors, function, &block, i, "array.get result type does not match array element type", instruction.location);
                    }
                    break;
                case Opcode::ArraySet:
                    requireNoResult(); requireOperands(3);
                    if (instruction.operands.size() == 3) {
                        const auto array = operandType(instruction.operands[0], values);
                        const auto index = operandType(instruction.operands[1], values);
                        const auto value = operandType(instruction.operands[2], values);
                        if (array && array->kind != TypeKind::Array)
                            addError(errors, function, &block, i, "array.set first operand must be an array", instruction.location);
                        if (index && index->kind != TypeKind::I64)
                            addError(errors, function, &block, i, "array.set index must be i64", instruction.location);
                        if (array && array->kind == TypeKind::Array && value && !array->name.empty() &&
                            array->name != "any" && typeName(*value) != array->name)
                            addError(errors, function, &block, i, "array.set value does not match array element type", instruction.location);
                    }
                    break;
                case Opcode::Length:
                    requireResult(); requireOperands(1);
                    if (instruction.result && instruction.result->type.kind != TypeKind::I64)
                        addError(errors, function, &block, i, "length result must have i64 type", instruction.location);
                    if (instruction.operands.size() == 1) {
                        const auto operand = operandType(instruction.operands.front(), values);
                        if (operand && operand->kind != TypeKind::Array && operand->kind != TypeKind::String)
                            addError(errors, function, &block, i, "length operand must be an array or string", instruction.location);
                    }
                    break;
                case Opcode::StringGet:
                    requireResult(); requireOperands(2);
                    if (instruction.operands.size() == 2) {
                        const auto stringType = operandType(instruction.operands[0], values);
                        const auto indexType = operandType(instruction.operands[1], values);
                        if (stringType && stringType->kind != TypeKind::String)
                            addError(errors, function, &block, i, "string.get first operand must be string", instruction.location);
                        if (indexType && indexType->kind != TypeKind::I64)
                            addError(errors, function, &block, i, "string.get index must be i64", instruction.location);
                        if (instruction.result && instruction.result->type.kind != TypeKind::String)
                            addError(errors, function, &block, i, "string.get result must be string", instruction.location);
                    }
                    break;
                case Opcode::EnumCreate:
                    requireResult(); requireOperands(0);
                    if (instruction.result && instruction.result->type.kind != TypeKind::Enum)
                        addError(errors, function, &block, i, "enum.create result must have enum type", instruction.location);
                    if (instruction.symbol.empty())
                        addError(errors, function, &block, i, "enum.create requires a variant symbol", instruction.location);
                    if (instruction.result) {
                        const auto definition = std::find_if(module.enumTypes.begin(), module.enumTypes.end(), [&](const EnumDefinition& item) { return item.name == instruction.result->type.name; });
                        if (definition == module.enumTypes.end() || std::find(definition->variants.begin(), definition->variants.end(), instruction.symbol) == definition->variants.end())
                            addError(errors, function, &block, i, "enum.create references an unknown enum variant", instruction.location);
                    }
                    break;
                case Opcode::StructCreate:
                    requireResult();
                    if (instruction.result && instruction.result->type.kind != TypeKind::Struct)
                        addError(errors, function, &block, i, "struct.create result must have struct type", instruction.location);
                    if (instruction.result) {
                        if (!instruction.symbol.empty() && instruction.symbol != instruction.result->type.name)
                            addError(errors, function, &block, i, "struct.create symbol does not match result type", instruction.location);
                        const auto definition = std::find_if(module.structTypes.begin(), module.structTypes.end(), [&](const StructDefinition& item) { return item.name == instruction.result->type.name; });
                        if (definition == module.structTypes.end()) addError(errors, function, &block, i, "struct.create references an unknown structure type", instruction.location);
                        else {
                            if (instruction.operands.size() != definition->fields.size()) addError(errors, function, &block, i, "struct.create field count does not match structure definition", instruction.location);
                            const auto count = std::min(instruction.operands.size(), definition->fields.size());
                            for (std::size_t field = 0; field < count; ++field) {
                                const auto actual = operandType(instruction.operands[field], values);
                                if (actual && !compatibleTypes(definition->fields[field].type, *actual)) addError(errors, function, &block, i, "struct.create field type does not match structure definition", instruction.location);
                            }
                        }
                    }
                    break;
                case Opcode::FieldGet:
                    requireResult(); requireOperands(2);
                    if (instruction.operands.size() == 2) {
                        const auto object = operandType(instruction.operands[0], values);
                        const auto* fieldName = std::get_if<Constant>(&instruction.operands[1]);
                        if (!object || object->kind != TypeKind::Struct) addError(errors, function, &block, i, "field.get first operand must be a struct", instruction.location);
                        else if (!fieldName || fieldName->type.kind != TypeKind::String || !std::holds_alternative<std::string>(fieldName->value)) addError(errors, function, &block, i, "field.get requires a constant string field name", instruction.location);
                        else {
                            const auto definition = std::find_if(module.structTypes.begin(), module.structTypes.end(), [&](const StructDefinition& item) { return item.name == object->name; });
                            if (definition == module.structTypes.end()) addError(errors, function, &block, i, "field.get references an unknown structure type", instruction.location);
                            else {
                                const auto field = std::find_if(definition->fields.begin(), definition->fields.end(), [&](const StructFieldDefinition& item) { return item.name == std::get<std::string>(fieldName->value); });
                                if (field == definition->fields.end()) addError(errors, function, &block, i, "field.get references an unknown field", instruction.location);
                                else if (instruction.result && !compatibleTypes(field->type, instruction.result->type)) addError(errors, function, &block, i, "field.get result type does not match field type", instruction.location);
                            }
                        }
                    }
                    break;
                case Opcode::FieldSet:
                    requireNoResult(); requireOperands(3);
                    if (instruction.operands.size() == 3) {
                        const auto object = operandType(instruction.operands[0], values);
                        const auto* fieldName = std::get_if<Constant>(&instruction.operands[1]);
                        const auto value = operandType(instruction.operands[2], values);
                        if (!object || object->kind != TypeKind::Struct) addError(errors, function, &block, i, "field.set first operand must be a struct", instruction.location);
                        else if (!fieldName || fieldName->type.kind != TypeKind::String || !std::holds_alternative<std::string>(fieldName->value)) addError(errors, function, &block, i, "field.set requires a constant string field name", instruction.location);
                        else {
                            const auto definition = std::find_if(module.structTypes.begin(), module.structTypes.end(), [&](const StructDefinition& item) { return item.name == object->name; });
                            if (definition == module.structTypes.end()) addError(errors, function, &block, i, "field.set references an unknown structure type", instruction.location);
                            else {
                                const auto field = std::find_if(definition->fields.begin(), definition->fields.end(), [&](const StructFieldDefinition& item) { return item.name == std::get<std::string>(fieldName->value); });
                                if (field == definition->fields.end()) addError(errors, function, &block, i, "field.set references an unknown field", instruction.location);
                                else if (value && !compatibleTypes(field->type, *value)) addError(errors, function, &block, i, "field.set value type does not match field type", instruction.location);
                            }
                        }
                    }
                    break;
                case Opcode::Phi: {
                    requireResult();
                    if (!instruction.operands.empty() || !instruction.targets.empty() || !instruction.symbol.empty())
                        addError(errors, function, &block, i, "phi uses incoming edges, not ordinary operands, targets, or symbols", instruction.location);
                    for (std::size_t prior = 0; prior < i; ++prior) if (block.instructions[prior].opcode != Opcode::Phi) {
                        addError(errors, function, &block, i, "phi instructions must appear before non-phi instructions", instruction.location); break;
                    }
                    std::unordered_set<BlockId> seen;
                    for (const auto& incoming : instruction.incoming) {
                        if (!seen.insert(incoming.predecessor).second)
                            addError(errors, function, &block, i, "phi has duplicate incoming predecessor", instruction.location);
                        if (!blocks.contains(incoming.predecessor)) {
                            addError(errors, function, &block, i, "phi references missing predecessor block", instruction.location); continue;
                        }
                        if (!predecessors[block.id].contains(incoming.predecessor))
                            addError(errors, function, &block, i, "phi incoming block is not a CFG predecessor", instruction.location);
                        const auto actual = operandType(incoming.value, values);
                        if (actual && instruction.result && !compatibleTypes(instruction.result->type, *actual))
                            addError(errors, function, &block, i, "phi incoming value type does not match result type", instruction.location);
                        if (const auto* literal = std::get_if<Constant>(&incoming.value); literal && !constantPayloadMatches(*literal))
                            addError(errors, function, &block, i, "phi incoming constant payload does not match its declared type", instruction.location);
                        if (const auto* ref = std::get_if<ValueRef>(&incoming.value)) {
                            const auto def = definitionSites.find(ref->id);
                            if (!values.contains(ref->id)) addError(errors, function, &block, i, "phi uses undefined value %" + std::to_string(ref->id), instruction.location);
                            else if (def != definitionSites.end()) {
                                const auto defBlock = def->second.first;
                                const auto* pred = blocks.at(incoming.predecessor);
                                const std::size_t termIndex = pred->instructions.empty() ? 0 : pred->instructions.size()-1;
                                if (defBlock == incoming.predecessor) {
                                    if (def->second.second >= termIndex) addError(errors, function, &block, i, "phi incoming value is not defined before predecessor terminator", instruction.location);
                                } else if (!reachable.contains(incoming.predecessor) || !dominators.contains(incoming.predecessor) || !dominators.at(incoming.predecessor).contains(defBlock))
                                    addError(errors, function, &block, i, "phi incoming value definition does not dominate its predecessor edge", instruction.location);
                            }
                        }
                    }
                    if (seen.size() != predecessors[block.id].size())
                        addError(errors, function, &block, i, "phi must have exactly one incoming value for every CFG predecessor", instruction.location);
                    break;
                }
                case Opcode::IntrinsicCall: {
                    const auto& n = instruction.symbol;
                    auto numeric = [&](std::size_t k) { if (k >= instruction.operands.size()) return false; auto t = operandType(instruction.operands[k], values); return t && (t->kind == TypeKind::I64 || t->kind == TypeKind::F64); };
                    if (n == "print") { requireNoResult(); break; }
                    if (n == "to_string") {
                        requireOperands(1); requireResult();
                        if (instruction.operands.size()==1) {
                            auto t=operandType(instruction.operands[0],values);
                            if (!t || (t->kind!=TypeKind::I64 && t->kind!=TypeKind::F64 && t->kind!=TypeKind::Bool && t->kind!=TypeKind::String))
                                addError(errors,function,&block,i,"to_string requires a scalar value",instruction.location);
                        }
                        if (instruction.result && instruction.result->type!=Type::stringType())
                            addError(errors,function,&block,i,"to_string result must be string",instruction.location);
                        break;
                    }
                    if (n == "write_text") {
                        requireOperands(2); requireResult();
                        if (instruction.operands.size()==2) {
                            auto a=operandType(instruction.operands[0],values), b=operandType(instruction.operands[1],values);
                            if (!a || !b || a->kind!=TypeKind::String || b->kind!=TypeKind::String)
                                addError(errors,function,&block,i,"write_text requires path and contents strings",instruction.location);
                        }
                        if (instruction.result && instruction.result->type!=Type::boolType())
                            addError(errors,function,&block,i,"write_text result must be bool",instruction.location);
                        break;
                    }
                    if(n.rfind("orbit.profiler.",0)==0||n.rfind("orbit.resources.",0)==0){
                        const bool profiler=n.rfind("orbit.profiler.",0)==0;const auto method=n.substr(profiler?15:16);std::size_t count=(!profiler&&method=="set_warning_limit")?1:0;Type rt=Type::i64Type();
                        if(profiler){if(method!="statements"&&method!="function_calls"&&method!="loop_iterations"&&method!="max_call_depth"&&method!="elapsed_ms"&&method!="reset"&&method!="report")addError(errors,function,&block,i,"unknown profiler intrinsic",instruction.location);}
                        else {if(method=="set_warning_limit")rt=Type::boolType();else if(method=="warning_exceeded")rt=Type::boolType();else if(method!="asset_count"&&method!="instance_count"&&method!="vertex_count"&&method!="triangle_count"&&method!="window_count"&&method!="estimated_bytes"&&method!="warning_limit")addError(errors,function,&block,i,"unknown resource intrinsic",instruction.location);}
                        requireOperands(count);requireResult();if(method=="set_warning_limit"&&count==1){auto t=operandType(instruction.operands[0],values);if(!t||t->kind!=TypeKind::I64)addError(errors,function,&block,i,"resource warning limit expects an integer",instruction.location);}if(instruction.result&&instruction.result->type!=rt)addError(errors,function,&block,i,"incorrect result type for diagnostic intrinsic",instruction.location);break;
                    }
                    std::size_t arity = 0; Type resultType{TypeKind::Void,{}}; bool unary=false, binary=false;
                    if (n=="sin"||n=="cos"||n=="tan"||n=="asin"||n=="acos"||n=="atan"||n=="log"||n=="log10"||n=="exp"||n=="sqrt"||n=="abs"||n=="degrees"||n=="radians") { arity=1; unary=true; resultType=Type::f64Type(); }
                    else if (n=="floor"||n=="ceil"||n=="round") { arity=1; unary=true; resultType=Type::i64Type(); }
                    else if (n=="pow"||n=="min"||n=="max"||n=="atan2"||n=="hypot") { arity=2; binary=true; resultType=Type::f64Type(); }
                    else if (n=="push") { arity=2; resultType=Type::i64Type(); }
                    else if (n=="pop") { arity=1; resultType=Type{TypeKind::Any,{}}; }
                    else if (n=="upper"||n=="lower"||n=="substring"||n=="char_at"||n=="type_of"||n=="is_number"||n=="is_string"||n=="is_bool"||n=="is_empty"||n=="is_finite"||n=="is_nan"||n=="is_infinite"||n=="is_even"||n=="is_odd"||n=="sign"||n=="is_ascii"||n=="is_alpha"||n=="is_digit"||n=="is_alnum"||n=="is_whitespace"||n=="json_escape"||n=="json_get_string"||n.rfind("olje_",0)==0||n=="http_get"||n=="http_post"||n=="assert"||n=="str"||n=="map_range"||n=="array_slice"||n=="array_concat"||n=="array_sort"||n=="array_find"||n=="array_map"||n=="array_filter"||n=="to_int"||n=="to_float"||n=="len"||n=="trim"||n=="trim_start"||n=="trim_end"||n=="reverse"||n=="contains"||n=="starts_with"||n=="ends_with"||n=="replace"||n=="repeat"||n=="index_of"||n=="last_index_of"||n=="split"||n=="join"||n=="clear"||n=="has_index"||n=="array_capacity"||n=="array_shrink_to_fit"||n=="array_reserve"||n=="remove"||n=="has"||n=="insert"||n=="random_int"||n=="random_float"||n=="clock_ms"||n=="current_dir"||n=="sleep_ms"||n=="file_exists"||n=="read_text"||n=="append_text"||n=="file_size"||n=="file_delete"||n=="make_dir"||n=="is_dir"||n=="is_file"||n=="list_dir"||n=="read_lines"||n=="write_lines"||n=="path_join"||n=="path_absolute"||n=="path_normalize"||n=="path_filename"||n=="path_stem"||n=="path_extension"||n=="path_parent"||n=="path_is_absolute"||n=="copy_file"||n=="rename_path") {
                        std::size_t count=1; resultType=Type::voidType();
                        if(n=="clock_ms"||n=="current_dir") count=0;
                        else if(n=="map_range") count=5;
                        else if(n=="substring"||n=="array_slice"||n=="replace"||n=="insert"||n=="olje_set") count=3;
                        else if(n=="http_post"||n=="olje_get_string"||n=="olje_get_number"||n=="olje_get_bool"||n=="olje_get_array"||n=="olje_get_object"||n=="olje_remove"||n=="contains"||n=="starts_with"||n=="ends_with"||n=="index_of"||n=="last_index_of"||n=="repeat"||n=="split"||n=="join"||n=="has_index"||n=="array_reserve"||n=="remove"||n=="has"||n=="random_int"||n=="random_float"||n=="sleep_ms"||n=="append_text"||n=="write_lines"||n=="path_join"||n=="copy_file"||n=="rename_path"||n=="char_at"||n=="assert"||n=="json_get_string"||n=="array_concat"||n=="array_find"||n=="array_map"||n=="array_filter") count=2;
                        if(n=="sign"||n=="array_find"||n=="to_int"||n=="len"||n=="index_of"||n=="last_index_of"||n=="array_capacity"||n=="array_shrink_to_fit"||n=="array_reserve"||n=="clear"||n=="insert"||n=="file_size"||n=="sleep_ms"||n=="clock_ms"||n=="remove") resultType=Type::i64Type();
                        else if(n=="http_get"||n=="http_post"||n=="olje_parse"||n=="olje_stringify"||n=="olje_get_string"||n=="olje_get_array"||n=="olje_get_object"||n=="olje_set"||n=="olje_remove"||n=="upper"||n=="lower"||n=="substring"||n=="char_at"||n=="type_of"||n=="json_escape"||n=="json_get_string"||n=="str"||n=="trim"||n=="trim_start"||n=="trim_end"||n=="replace"||n=="repeat"||n=="join"||n=="path_join"||n=="path_absolute"||n=="path_normalize"||n=="path_filename"||n=="path_stem"||n=="path_extension"||n=="path_parent"||n=="current_dir"||n=="read_text") resultType=Type::stringType();
                        else if(n=="split"||n=="list_dir"||n=="read_lines") resultType=Type::arrayType("string");
                        else if(n=="olje_get_number"||n=="random_float"||n=="map_range"||n=="to_float") resultType=Type::f64Type();
                        else if(n=="olje_valid"||n=="olje_get_bool"||n=="is_number"||n=="is_string"||n=="is_bool"||n=="is_empty"||n=="is_finite"||n=="is_nan"||n=="is_infinite"||n=="is_even"||n=="is_odd"||n=="is_ascii"||n=="is_alpha"||n=="is_digit"||n=="is_alnum"||n=="is_whitespace"||n=="assert"||n=="contains"||n=="starts_with"||n=="ends_with"||n=="has_index"||n=="has"||n=="file_exists"||n=="file_delete"||n=="make_dir"||n=="is_dir"||n=="is_file"||n=="path_is_absolute"||n=="copy_file"||n=="rename_path"||n=="write_lines"||n=="append_text") resultType=Type::boolType();
                        if((n=="array_slice"||n=="array_concat"||n=="array_sort"||n=="array_filter")&&!instruction.operands.empty()){auto input=operandType(instruction.operands[0],values);if(input)resultType=*input;}
                        if(n=="array_map") resultType=Type::arrayType("any");
                        requireOperands(count); requireResult();
                        if(n=="reverse"&&instruction.operands.size()==1){auto input=operandType(instruction.operands[0],values);if(input)resultType=*input;}
                        if(n=="remove"&&instruction.operands.size()==2){auto input=operandType(instruction.operands[0],values);if(input){resultType=Type{TypeKind::Any,{}};}}
                        if(instruction.operands.size()==count) {
                            auto t=[&](std::size_t k){return operandType(instruction.operands[k],values);};
                            auto is=[&](std::size_t k,TypeKind kind){auto v=t(k);return v&&v->kind==kind;};
                            if((n=="http_get"||n=="http_post"||n.rfind("olje_",0)==0||n=="upper"||n=="lower"||n=="substring"||n=="char_at"||n=="json_escape"||n=="json_get_string")&&!is(0,TypeKind::String)) addError(errors,function,&block,i,n+" expects string input",instruction.location);
                            if(n=="http_post"&&!is(1,TypeKind::String)) addError(errors,function,&block,i,"http_post body must be a string",instruction.location);
                            if((n=="array_slice"||n=="array_concat"||n=="array_sort"||n=="array_find"||n=="array_map"||n=="array_filter")&&!is(0,TypeKind::Array)) addError(errors,function,&block,i,n+" expects array input",instruction.location);
                            if(n=="len"&&!(is(0,TypeKind::String)||is(0,TypeKind::Array))) addError(errors,function,&block,i,"len expects string or array",instruction.location);
                            if((n=="trim"||n=="trim_start"||n=="trim_end"||n=="replace"||n=="repeat"||n=="split"||n=="starts_with"||n=="ends_with")&&!is(0,TypeKind::String)) addError(errors,function,&block,i,n+" expects string input",instruction.location);
                            if((n=="clear"||n=="array_capacity"||n=="array_shrink_to_fit"||n=="array_reserve"||n=="remove"||n=="insert"||n=="has"||n=="has_index"||n=="join")&&!is(0,TypeKind::Array)) addError(errors,function,&block,i,n+" expects array input",instruction.location);
                            if((n=="path_join"||n=="copy_file"||n=="rename_path"||n=="append_text"||n=="write_lines")&&!is(0,TypeKind::String)) addError(errors,function,&block,i,n+" expects string path input",instruction.location);
                            if((n=="json_get_string"||n=="olje_get_string"||n=="olje_get_number"||n=="olje_get_bool"||n=="olje_get_array"||n=="olje_get_object"||n=="olje_remove"||n=="olje_set")&&!is(1,TypeKind::String)) addError(errors,function,&block,i,"json_get_string expects a string key",instruction.location);
                            if(n=="olje_set"&&!is(2,TypeKind::String)) addError(errors,function,&block,i,"olje_set JSON value must be a string",instruction.location);
                            if(n=="assert"&&(!is(0,TypeKind::Bool)||!is(1,TypeKind::String))) addError(errors,function,&block,i,"assert expects bool condition and string message",instruction.location);
                            if((n=="substring"||n=="array_slice")&&(!is(1,TypeKind::I64)||!is(2,TypeKind::I64))) addError(errors,function,&block,i,n+" indexes must be integers",instruction.location);
                            if(n=="char_at"&&!is(1,TypeKind::I64)) addError(errors,function,&block,i,"char_at index must be an integer",instruction.location);
                            if(n=="array_concat"&&!is(1,TypeKind::Array)) addError(errors,function,&block,i,"array_concat expects two arrays",instruction.location);
                            if((n=="array_map"||n=="array_filter")&&!is(1,TypeKind::String)) addError(errors,function,&block,i,n+" callback must be a function name string",instruction.location);
                        }
                        if(instruction.result&&n!="remove"&&instruction.result->type!=resultType) addError(errors,function,&block,i,"incorrect result type for intrinsic '"+n+"'",instruction.location);
                        break;
                    }
                    else if (n.rfind("og3d_asset.",0)==0) {
                        const auto method=n.substr(11);
                        resultType=Type::i64Type();
                        if(method=="Create"||method=="AssetCount"||method=="InstanceCount") arity=0;
                        else if(method=="Clone"||method=="Clear"||method=="VertexCount"||method=="TriangleCount"||method=="Remove"||method=="Unload") arity=1;
                        else if(method=="Load"||method=="Validate") { arity=1; if(method=="Validate") resultType=Type::boolType(); }
                        else if(method=="Save") { arity=2; resultType=Type::boolType(); }
                        else if(method=="SetVertex") arity=5;
                        else if(method=="AddVertex"||method=="Spawn") arity=4;
                        else if(method=="AddTriangle"||method=="SetColor") arity=4;
                        else if(method=="SetName") arity=2;
                        else if(method=="SetPosition"||method=="SetRotation"||method=="SetScale") arity=4;
                        else if(method=="SetVisible"||method=="Draw") arity=2;
                        else { addError(errors,function,&block,i,"unknown ORBIT ASSET ENGINE intrinsic '"+n+"'",instruction.location); break; }
                        requireOperands(arity); requireResult();
                        if(instruction.operands.size()==arity) {
                            auto typeAt=[&](std::size_t k){return operandType(instruction.operands[k],values);};
                            auto isInt=[&](std::size_t k){auto t=typeAt(k);return t&&t->kind==TypeKind::I64;};
                            auto isNum=[&](std::size_t k){auto t=typeAt(k);return t&&(t->kind==TypeKind::I64||t->kind==TypeKind::F64);};
                            auto isStr=[&](std::size_t k){auto t=typeAt(k);return t&&t->kind==TypeKind::String;};
                            auto isBool=[&](std::size_t k){auto t=typeAt(k);return t&&t->kind==TypeKind::Bool;};
                            bool valid=true;
                            if(method=="Load"||method=="Validate") valid=isStr(0);
                            else if(method=="Save") valid=isInt(0)&&isStr(1);
                            else if(method=="SetName") valid=isInt(0)&&isStr(1);
                            else if(method=="SetVisible") valid=isInt(0)&&isBool(1);
                            else if(method=="Draw") valid=isInt(0)&&isInt(1);
                            else if(method=="SetVertex") valid=isInt(0)&&isInt(1)&&isNum(2)&&isNum(3)&&isNum(4);
                            else if(method=="AddVertex"||method=="Spawn"||method=="SetPosition"||method=="SetRotation"||method=="SetScale") valid=isInt(0)&&isNum(1)&&isNum(2)&&isNum(3);
                            else if(method=="AddTriangle"||method=="SetColor") valid=isInt(0)&&isInt(1)&&isInt(2)&&isInt(3);
                            else if(arity==1) valid=isInt(0);
                            else if(arity==0) valid=true;
                            if(!valid) addError(errors,function,&block,i,"invalid argument types for ORBIT ASSET ENGINE intrinsic '"+n+"'",instruction.location);
                        }
                        if(instruction.result&&instruction.result->type!=resultType) addError(errors,function,&block,i,"incorrect result type for ORBIT ASSET ENGINE intrinsic '"+n+"'",instruction.location);
                        break;
                    }
                    else { addError(errors,function,&block,i,"unknown IR intrinsic '"+n+"'",instruction.location); break; }
                    requireOperands(arity);
                    if (instruction.operands.size()==arity) {
                        if (unary && !numeric(0)) addError(errors,function,&block,i,"math intrinsic requires a numeric argument",instruction.location);
                        if (binary && (!numeric(0)||!numeric(1))) addError(errors,function,&block,i,"math intrinsic requires numeric arguments",instruction.location);
                        if (binary) { auto a=operandType(instruction.operands[0],values), b=operandType(instruction.operands[1],values); if(a&&b&&a->kind!=b->kind) addError(errors,function,&block,i,"math intrinsic arguments must use the same numeric type",instruction.location); }
                        if (n=="push"||n=="pop") {
                            auto a=operandType(instruction.operands[0],values);
                            if(a&&a->kind!=TypeKind::Array) addError(errors,function,&block,i,"array intrinsic first argument must be an array",instruction.location);
                            if(n=="push"&&a&&a->kind==TypeKind::Array&&!a->name.empty()&&a->name!="any") { auto v=operandType(instruction.operands[1],values); if(v&&typeName(*v)!=a->name) addError(errors,function,&block,i,"push value type does not match array element type",instruction.location); }
                            if(n=="pop"&&a&&a->kind==TypeKind::Array&&!a->name.empty()&&a->name!="any") { auto elem=typeFromEncodedName(a->name); if(elem) resultType=*elem; }
                        }
                    }
                    requireResult(); if(instruction.result&&instruction.result->type!=resultType) addError(errors,function,&block,i,"intrinsic result type does not match its signature",instruction.location);
                    break;
                }
                case Opcode::ExternalCall: {
                    const auto callee=externalCallSignatures.find(instruction.symbol);
                    if(instruction.symbol.empty()||callee==externalCallSignatures.end()) { addError(errors,function,&block,i,"external call references an undeclared symbol",instruction.location); break; }
                    if(instruction.operands.size()!=callee->second.parameters.size()) addError(errors,function,&block,i,"external call argument count does not match declaration",instruction.location);
                    else for(std::size_t a=0;a<instruction.operands.size();++a) { auto actual=operandType(instruction.operands[a],values); if(actual&&!compatibleTypes(callee->second.parameters[a],*actual)) addError(errors,function,&block,i,"external call argument type mismatch",instruction.location); }
                    if(callee->second.returnType.kind==TypeKind::Void) requireNoResult(); else { requireResult(); if(instruction.result&&instruction.result->type!=callee->second.returnType) addError(errors,function,&block,i,"external call result type does not match declaration",instruction.location); }
                    break;
                }
                case Opcode::GraphicsWindowCreate: case Opcode::GraphicsWindowClear:
                case Opcode::GraphicsWindowRect: case Opcode::GraphicsWindowText:
                case Opcode::GraphicsWindowPresent: case Opcode::GraphicsWindowPoll:
                case Opcode::GraphicsWindowClose: case Opcode::GraphicsWindowSetTitle:
                case Opcode::GraphicsWindowSetSize: case Opcode::GraphicsWindowDelay:
                case Opcode::GraphicsInputKeyDown: case Opcode::GraphicsInputKeyPressed:
                case Opcode::GraphicsInputText: case Opcode::GraphicsInputMouseX:
                case Opcode::GraphicsInputMouseY: case Opcode::GraphicsInputMouseDown:
                case Opcode::GraphicsInputMousePressed: case Opcode::Graphics3DCamera:
                case Opcode::Graphics3DLine: case Opcode::Graphics3DCube: case Opcode::Graphics3DTriangle:
                case Opcode::Graphics3DSolidCube: case Opcode::Graphics3DSetRenderDistance:
                case Opcode::Graphics3DSetWireframe: case Opcode::Graphics3DSetVsync:
                case Opcode::Graphics3DSetFpsLimit: {
                    std::vector<Type> expected;
                    Type resultType = Type::i64Type();
                    switch (instruction.opcode) {
                    case Opcode::GraphicsWindowCreate: expected={Type::stringType(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::GraphicsWindowClear: expected={Type::i64Type(),Type::i64Type(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::GraphicsWindowRect: expected=std::vector<Type>(8,Type::i64Type()); break;
                    case Opcode::GraphicsWindowText: expected={Type::i64Type(),Type::i64Type(),Type::i64Type(),Type::stringType(),Type::i64Type(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::GraphicsWindowPresent: case Opcode::GraphicsWindowPoll: case Opcode::GraphicsWindowClose:
                    case Opcode::GraphicsInputMouseX: case Opcode::GraphicsInputMouseY: case Opcode::GraphicsInputText:
                        expected={Type::i64Type()}; break;
                    case Opcode::GraphicsWindowSetTitle: expected={Type::i64Type(),Type::stringType()}; break;
                    case Opcode::GraphicsWindowSetSize: expected={Type::i64Type(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::GraphicsWindowDelay: expected={Type::i64Type()}; break;
                    case Opcode::GraphicsInputKeyDown: case Opcode::GraphicsInputKeyPressed:
                        expected={Type::i64Type(),Type::stringType()}; break;
                    case Opcode::GraphicsInputMouseDown: case Opcode::GraphicsInputMousePressed:
                        expected={Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::Graphics3DCamera:
                        expected={Type::i64Type(),Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}}}; break;
                    case Opcode::Graphics3DLine:
                        expected={Type::i64Type(),Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type::i64Type(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::Graphics3DCube: case Opcode::Graphics3DSolidCube:
                        expected={Type::i64Type(),Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type::i64Type(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::Graphics3DTriangle:
                        expected={Type::i64Type(),Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type{TypeKind::Any,{}},Type::i64Type(),Type::i64Type(),Type::i64Type()}; break;
                    case Opcode::Graphics3DSetRenderDistance: expected={Type::i64Type(),Type{TypeKind::Any,{}}}; break;
                    case Opcode::Graphics3DSetWireframe: case Opcode::Graphics3DSetVsync:
                        expected={Type::i64Type(),Type::boolType()}; break;
                    case Opcode::Graphics3DSetFpsLimit: expected={Type::i64Type(),Type::i64Type()}; break;
                    default: break;
                    }
                    if (instruction.opcode==Opcode::GraphicsWindowPoll ||
                        instruction.opcode==Opcode::GraphicsInputKeyDown || instruction.opcode==Opcode::GraphicsInputKeyPressed ||
                        instruction.opcode==Opcode::GraphicsInputMouseDown || instruction.opcode==Opcode::GraphicsInputMousePressed)
                        resultType=Type::boolType();
                    else if (instruction.opcode==Opcode::GraphicsInputText) resultType=Type::stringType();
                    requireOperands(expected.size()); requireResult();
                    if (instruction.operands.size()==expected.size()) for (std::size_t a=0;a<expected.size();++a) {
                        auto actual=operandType(instruction.operands[a],values);
                        if (actual && ((expected[a].kind==TypeKind::Any && actual->kind!=TypeKind::I64 && actual->kind!=TypeKind::F64) ||
                                       (expected[a].kind!=TypeKind::Any && *actual!=expected[a])))
                            addError(errors,function,&block,i,"native graphics instruction argument type mismatch",instruction.location);
                    }
                    if (instruction.result && instruction.result->type!=resultType)
                        addError(errors,function,&block,i,"native graphics instruction result type mismatch",instruction.location);
                    break;
                }
                case Opcode::IntToFloat: case Opcode::FloatToInt: {
                    requireResult(); requireOperands(1);
                    if(instruction.operands.size()==1&&instruction.result) { auto src=operandType(instruction.operands.front(),values); Type from=instruction.opcode==Opcode::IntToFloat?Type::i64Type():Type::f64Type(); Type to=instruction.opcode==Opcode::IntToFloat?Type::f64Type():Type::i64Type(); if(src&&*src!=from) addError(errors,function,&block,i,"cast source type is incorrect",instruction.location); if(instruction.result->type!=to) addError(errors,function,&block,i,"cast result type is incorrect",instruction.location); }
                    break;
                }
                case Opcode::Branch:
                    requireNoResult(); requireOperands(0);
                    if (instruction.targets.size() != 1) addError(errors, function, &block, i, "branch requires exactly one target", instruction.location);
                    break;
                case Opcode::ConditionalBranch:
                    requireNoResult(); requireOperands(1);
                    if (instruction.targets.size() != 2) addError(errors, function, &block, i, "conditional branch requires exactly two targets", instruction.location);
                    else if (instruction.operands.size() == 1) {
                        const auto condition = operandType(instruction.operands.front(), values);
                        if (condition && condition->kind != TypeKind::Bool)
                            addError(errors, function, &block, i, "conditional branch condition must be bool", instruction.location);
                    }
                    break;
                case Opcode::Return:
                    requireNoResult();
                    if (function.returnType.kind == TypeKind::Void) {
                        requireOperands(0);
                    } else {
                        requireOperands(1);
                        if (instruction.operands.size() == 1) {
                            const auto actual = operandType(instruction.operands.front(), values);
                            if (actual && !compatibleTypes(function.returnType, *actual))
                                addError(errors, function, &block, i, "return operand type does not match function return type", instruction.location);
                        }
                    }
                    break;
                }
                for (const auto target : instruction.targets) {
                    if (!blocks.contains(target))
                        addError(errors, function, &block, i, "branch target block " + std::to_string(target) + " does not exist", instruction.location);
                }
            }
        }
    }
    return errors.empty();
}

void dump(const Module& module, std::ostream& out) {
    out << "module \"" << module.name << "\"\n";
    for (const auto& structure : module.structTypes) {
        out << "struct " << structure.name << " {";
        for (std::size_t i = 0; i < structure.fields.size(); ++i) {
            if (i) out << ", ";
            out << structure.fields[i].name << ": " << typeName(structure.fields[i].type);
        }
        out << "}\n";
    }
    for (const auto& enumeration : module.enumTypes) {
        out << "enum " << enumeration.name << " {";
        for (std::size_t i = 0; i < enumeration.variants.size(); ++i) {
            if (i) out << ", ";
            out << enumeration.variants[i];
        }
        out << "}\n";
    }
    for (const auto& external : module.externalFunctions) {
        out << "extern @" << external.name << '(';
        for (std::size_t i=0;i<external.parameters.size();++i) { if(i) out << ", "; out << typeName(external.parameters[i]); }
        out << ") -> " << typeName(external.returnType) << " [" << external.callingConvention << "]\n";
    }
    for (const auto& function : module.functions) {
        out << "\nfunc @" << function.name << '(';
        for (std::size_t i = 0; i < function.parameters.size(); ++i) {
            if (i) out << ", ";
            const auto& parameter = function.parameters[i];
            out << '%' << parameter.id << ':' << typeName(parameter.type);
            if (!parameter.name.empty()) out << " (" << parameter.name << ')';
        }
        out << ") -> " << typeName(function.returnType) << " {\n";
        for (const auto& block : function.blocks) {
            out << block.name << " [" << block.id << "]:\n";
            for (const auto& instruction : block.instructions) {
                out << "  ";
                if (instruction.result) out << '%' << instruction.result->id << " = ";
                out << opcodeName(instruction.opcode);
                if (!instruction.symbol.empty()) out << " @" << instruction.symbol;
                for (const auto& operand : instruction.operands) out << ' ' << operandText(operand);
                if (instruction.opcode == Opcode::Phi) { out << " ["; for(std::size_t j=0;j<instruction.incoming.size();++j) { if(j) out << ", "; out << "bb" << instruction.incoming[j].predecessor << ": " << operandText(instruction.incoming[j].value); } out << "]"; }
                if (!instruction.targets.empty()) {
                    out << " ->";
                    for (const auto target : instruction.targets) out << " bb" << target;
                }
                if (!instruction.result && instruction.opcode == Opcode::Return && instruction.operands.empty()) {
                    // The bare 'ret' spelling is intentional for void returns.
                }
                out << '\n';
            }
        }
        out << "}\n";
    }
}

} // namespace orbit::ir
