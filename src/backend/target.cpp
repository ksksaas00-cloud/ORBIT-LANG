#include "orbit/backend/target.hpp"

namespace orbit::backend {
namespace {

TargetDescription windowsTarget(const std::string& triple) {
    TargetDescription target;
    target.triple = triple;
    target.architecture = Architecture::X86_64;
    target.operatingSystem = OperatingSystem::Windows;
    target.objectFormat = ObjectFormat::COFF;
    target.callingConvention = CallingConvention::MicrosoftX64;
    target.pointerSize = 8;
    target.pointerAlignment = 8;
    target.stackAlignment = 16;
    target.shadowSpaceSize = 32;
    target.redZoneSize = 0;
    target.integerArgumentRegisters = {"rcx", "rdx", "r8", "r9"};
    target.floatingArgumentRegisters = {"xmm0", "xmm1", "xmm2", "xmm3"};
    target.integerReturnRegisters = {"rax"};
    target.floatingReturnRegisters = {"xmm0"};
    target.callerSavedRegisters = {"rax", "rcx", "rdx", "r8", "r9", "r10", "r11",
                                   "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5"};
    target.calleeSavedRegisters = {"rbx", "rbp", "rdi", "rsi", "r12", "r13", "r14", "r15",
                                   "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11",
                                   "xmm12", "xmm13", "xmm14", "xmm15"};
    target.objectFileExtension = ".obj";
    target.executableExtension = ".exe";
    return target;
}

TargetDescription linuxTarget() {
    TargetDescription target;
    target.triple = "x86_64-linux-gnu";
    target.architecture = Architecture::X86_64;
    target.operatingSystem = OperatingSystem::Linux;
    target.objectFormat = ObjectFormat::ELF;
    target.callingConvention = CallingConvention::SystemVAMD64;
    target.pointerSize = 8;
    target.pointerAlignment = 8;
    target.stackAlignment = 16;
    target.shadowSpaceSize = 0;
    target.redZoneSize = 128;
    target.integerArgumentRegisters = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};
    target.floatingArgumentRegisters = {"xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"};
    target.integerReturnRegisters = {"rax", "rdx"};
    target.floatingReturnRegisters = {"xmm0", "xmm1"};
    target.callerSavedRegisters = {"rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11",
                                   "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
                                   "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15"};
    target.calleeSavedRegisters = {"rbx", "rbp", "r12", "r13", "r14", "r15"};
    target.objectFileExtension = ".o";
    target.executableExtension.clear();
    return target;
}

} // namespace

std::vector<std::string> supportedTargets() {
    return {"x86_64-windows-gnu", "x86_64-windows-msvc", "x86_64-linux-gnu"};
}

std::optional<TargetDescription> findTarget(const std::string& triple) {
    if (triple == "x86_64-windows-gnu" || triple == "x86_64-windows-msvc")
        return windowsTarget(triple);
    if (triple == "x86_64-linux-gnu") return linuxTarget();
    return std::nullopt;
}

std::optional<TypeLayout> scalarTypeLayout(const ir::Type& type,
                                           const TargetDescription& target) {
    switch (type.kind) {
    case ir::TypeKind::Bool: return TypeLayout{1, 1};
    case ir::TypeKind::I64: return TypeLayout{8, 8};
    case ir::TypeKind::F64: return TypeLayout{8, 8};
    case ir::TypeKind::Pointer: return TypeLayout{target.pointerSize, target.pointerAlignment};
    default: return std::nullopt;
    }
}

const char* objectFormatName(ObjectFormat format) noexcept {
    switch (format) {
    case ObjectFormat::COFF: return "COFF";
    case ObjectFormat::ELF: return "ELF";
    }
    return "unknown";
}

const char* callingConventionName(CallingConvention convention) noexcept {
    switch (convention) {
    case CallingConvention::MicrosoftX64: return "Microsoft x64";
    case CallingConvention::SystemVAMD64: return "System V AMD64";
    }
    return "unknown";
}

} // namespace orbit::backend
