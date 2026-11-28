#pragma once

#include "orbit/ir/ir.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace orbit::backend {

enum class Architecture { X86_64 };
enum class OperatingSystem { Windows, Linux };
enum class ObjectFormat { COFF, ELF };
enum class CallingConvention { MicrosoftX64, SystemVAMD64 };

struct TypeLayout {
    std::size_t size{0};
    std::size_t alignment{1};
};

struct TargetDescription {
    std::string triple;
    Architecture architecture{Architecture::X86_64};
    OperatingSystem operatingSystem{OperatingSystem::Windows};
    ObjectFormat objectFormat{ObjectFormat::COFF};
    CallingConvention callingConvention{CallingConvention::MicrosoftX64};

    std::size_t pointerSize{8};
    std::size_t pointerAlignment{8};
    std::size_t stackAlignment{16};
    std::size_t shadowSpaceSize{32};
    std::size_t redZoneSize{0};

    std::vector<std::string> integerArgumentRegisters;
    std::vector<std::string> floatingArgumentRegisters;
    std::vector<std::string> integerReturnRegisters;
    std::vector<std::string> floatingReturnRegisters;
    std::vector<std::string> callerSavedRegisters;
    std::vector<std::string> calleeSavedRegisters;

    std::string objectFileExtension;
    std::string executableExtension;
};

// Supported explicit target triples:
// x86_64-windows-gnu, x86_64-windows-msvc, x86_64-linux-gnu.
std::vector<std::string> supportedTargets();
std::optional<TargetDescription> findTarget(const std::string& triple);
std::optional<TypeLayout> scalarTypeLayout(const ir::Type& type,
                                           const TargetDescription& target);
const char* objectFormatName(ObjectFormat format) noexcept;
const char* callingConventionName(CallingConvention convention) noexcept;

} // namespace orbit::backend
