#include "orbit/backend/readiness.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

using namespace orbit;

static ir::Instruction result(ir::Opcode opcode, ir::ValueId id, ir::Type type,
                              std::vector<ir::Operand> operands = {}) {
    ir::Instruction instruction;
    instruction.opcode = opcode;
    instruction.result = ir::Value{id, std::move(type), {}};
    instruction.operands = std::move(operands);
    return instruction;
}

static ir::Instruction effect(ir::Opcode opcode, std::vector<ir::Operand> operands = {},
                              std::vector<ir::BlockId> targets = {}) {
    ir::Instruction instruction;
    instruction.opcode = opcode;
    instruction.operands = std::move(operands);
    instruction.targets = std::move(targets);
    return instruction;
}

int main() {
    const auto targets = backend::supportedTargets();
    assert(targets.size() == 3);

    const auto win = backend::findTarget("x86_64-windows-gnu");
    assert(win && win->objectFormat == backend::ObjectFormat::COFF);
    assert(win->callingConvention == backend::CallingConvention::MicrosoftX64);
    assert(win->shadowSpaceSize == 32 && win->redZoneSize == 0);
    assert(win->integerArgumentRegisters.size() == 4);
    assert(win->integerArgumentRegisters[0] == "rcx");

    const auto msvc = backend::findTarget("x86_64-windows-msvc");
    assert(msvc && msvc->callingConvention == backend::CallingConvention::MicrosoftX64);
    const auto linux = backend::findTarget("x86_64-linux-gnu");
    assert(linux && linux->objectFormat == backend::ObjectFormat::ELF);
    assert(linux->shadowSpaceSize == 0 && linux->redZoneSize == 128);
    assert(linux->integerArgumentRegisters.front() == "rdi");
    assert(!backend::findTarget("aarch64-unknown-linux-gnu"));

    const auto i64Layout = backend::scalarTypeLayout(ir::Type::i64Type(), *win);
    const auto boolLayout = backend::scalarTypeLayout(ir::Type::boolType(), *win);
    const auto ptrLayout = backend::scalarTypeLayout(ir::Type::named(ir::TypeKind::Pointer, "i64"), *win);
    assert(i64Layout && i64Layout->size == 8 && i64Layout->alignment == 8);
    assert(boolLayout && boolLayout->size == 1 && boolLayout->alignment == 1);
    assert(ptrLayout && ptrLayout->size == 8 && ptrLayout->alignment == 8);
    assert(!backend::scalarTypeLayout(ir::Type::stringType(), *win));

    ir::Module module;
    module.name = "backend_scalar_test";
    ir::Function function;
    function.name = "main";
    function.returnType = ir::Type::i64Type();
    ir::BasicBlock entry{0, "entry", {}};
    entry.instructions.push_back(result(ir::Opcode::Constant, 0, ir::Type::i64Type(),
        {ir::Constant{ir::Type::i64Type(), std::int64_t{20}}}));
    entry.instructions.push_back(result(ir::Opcode::Constant, 1, ir::Type::i64Type(),
        {ir::Constant{ir::Type::i64Type(), std::int64_t{22}}}));
    entry.instructions.push_back(result(ir::Opcode::Add, 2, ir::Type::i64Type(),
        {ir::ValueRef{0}, ir::ValueRef{1}}));
    entry.instructions.push_back(effect(ir::Opcode::Return, {ir::ValueRef{2}}));
    function.blocks.push_back(std::move(entry));
    module.functions.push_back(std::move(function));

    backend::ReadinessReport report;
    assert(backend::checkReadiness(module, *win, report));
    assert(report.ready());
    assert(report.functionsChecked == 1);
    assert(report.instructionsChecked == 4);
    assert(report.supportedInstructions == 4);
    assert(!report.warnings.empty());

    ir::Module unsupported = module;
    unsupported.functions.front().blocks.front().instructions.insert(
        unsupported.functions.front().blocks.front().instructions.begin() + 2,
        result(ir::Opcode::Constant, 3, ir::Type::stringType(),
               {ir::Constant{ir::Type::stringType(), std::string("not lowered")}}));
    // Keep the fixture verifier-valid while ensuring the backend subset rejects strings.
    unsupported.functions.front().blocks.front().instructions.back().operands = {ir::ValueRef{2}};
    assert(!backend::checkReadiness(unsupported, *win, report));
    assert(!report.errors.empty());

    return 0;
}
