#include "orbit/backend/readiness.hpp"

#include <sstream>

namespace orbit::backend {
namespace {

bool supportedValueType(const ir::Type& type, const TargetDescription& target) {
    return type.kind == ir::TypeKind::Void || scalarTypeLayout(type, target).has_value();
}

bool supportedOpcode(ir::Opcode opcode) {
    using ir::Opcode;
    switch (opcode) {
    case Opcode::Constant:
    case Opcode::Add: case Opcode::Subtract: case Opcode::Multiply:
    case Opcode::Divide: case Opcode::Modulo: case Opcode::Not:
    case Opcode::Equal: case Opcode::NotEqual: case Opcode::Less:
    case Opcode::LessEqual: case Opcode::Greater: case Opcode::GreaterEqual:
    case Opcode::Phi: case Opcode::Branch: case Opcode::ConditionalBranch:
    case Opcode::Call: case Opcode::ExternalCall:
    case Opcode::Return:
        return true;
    default:
        return false;
    }
}

std::string where(const ir::Function& function, const ir::BasicBlock* block,
                  std::size_t index) {
    std::ostringstream out;
    out << "function '" << function.name << "'";
    if (block) out << ", block '" << block->name << "', instruction " << index;
    return out.str();
}

} // namespace

bool checkReadiness(const ir::Module& module, const TargetDescription& target,
                    ReadinessReport& report) {
    report = {};
    if (target.pointerSize == 0 || target.pointerAlignment == 0 || target.stackAlignment == 0) {
        report.errors.push_back("target description has invalid pointer or stack layout values");
        return false;
    }
    std::vector<ir::VerificationError> verification;
    if (!ir::verify(module, verification)) {
        for (const auto& error : verification)
            report.errors.push_back("IR verification: " + error.function + "/" + error.block + ": " + error.message);
        return false;
    }

    if (!module.structTypes.empty() || !module.enumTypes.empty())
        report.errors.push_back("aggregate type layout/lowering is not part of the current scalar backend subset");
    for(const auto& external:module.externalFunctions){
        if(external.callingConvention!="c")report.errors.push_back("external function '"+external.name+"' uses unsupported calling convention '"+external.callingConvention+"'");
        if(external.returnType.kind!=ir::TypeKind::Void&&!supportedValueType(external.returnType,target))report.errors.push_back("external function '"+external.name+"' has unsupported return type '"+ir::typeName(external.returnType)+"'");
        for(const auto& parameter:external.parameters)if(!supportedValueType(parameter,target)||parameter.kind==ir::TypeKind::Void)report.errors.push_back("external function '"+external.name+"' has unsupported parameter type '"+ir::typeName(parameter)+"'");
    }

    for (const auto& function : module.functions) {
        ++report.functionsChecked;
        if (!supportedValueType(function.returnType, target))
            report.errors.push_back("function '" + function.name + "' has unsupported return type '" + ir::typeName(function.returnType) + "'");
        for (const auto& parameter : function.parameters) {
            if (!supportedValueType(parameter.type, target) || parameter.type.kind == ir::TypeKind::Void)
                report.errors.push_back("function '" + function.name + "' has unsupported parameter type '" + ir::typeName(parameter.type) + "'");
        }
        for (const auto& block : function.blocks) {
            for (std::size_t index = 0; index < block.instructions.size(); ++index) {
                const auto& instruction = block.instructions[index];
                ++report.instructionsChecked;
                if (!supportedOpcode(instruction.opcode)) {
                    report.errors.push_back(where(function, &block, index) + " uses unsupported opcode '" + ir::opcodeName(instruction.opcode) + "'");
                    continue;
                }
                if (instruction.result && (instruction.result->type.kind == ir::TypeKind::Void || !supportedValueType(instruction.result->type, target)))
                    report.errors.push_back(where(function, &block, index) + " produces unsupported type '" + ir::typeName(instruction.result->type) + "'");
                for (const auto& operand : instruction.operands) {
                    if (const auto* constant = std::get_if<ir::Constant>(&operand)) {
                        if (!supportedValueType(constant->type, target) || constant->type.kind == ir::TypeKind::Void)
                            report.errors.push_back(where(function, &block, index) + " contains unsupported constant type '" + ir::typeName(constant->type) + "'");
                    }
                }
                for (const auto& incoming : instruction.incoming) {
                    if (const auto* constant = std::get_if<ir::Constant>(&incoming.value)) {
                        if (!supportedValueType(constant->type, target) || constant->type.kind == ir::TypeKind::Void)
                            report.errors.push_back(where(function, &block, index) + " contains unsupported PHI constant type '" + ir::typeName(constant->type) + "'");
                    }
                }
                ++report.supportedInstructions;
            }
        }
    }

    if (module.functions.empty()) report.errors.push_back("module contains no functions");
    if (!report.errors.empty()) return false;
    report.warnings.push_back("readiness only: target instruction selection, register allocation, object emission, and linking are not implemented");
    return true;
}

} // namespace orbit::backend
