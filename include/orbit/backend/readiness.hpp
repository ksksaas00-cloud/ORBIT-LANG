#pragma once

#include "orbit/backend/target.hpp"
#include "orbit/ir/ir.hpp"

#include <string>
#include <vector>

namespace orbit::backend {

struct ReadinessReport {
    std::size_t functionsChecked{0};
    std::size_t instructionsChecked{0};
    std::size_t supportedInstructions{0};
    std::vector<std::string> errors;
    std::vector<std::string> warnings;

    bool ready() const noexcept { return errors.empty(); }
};

// Checks the deliberately small scalar/control-flow subset planned for the
// first machine lowering pass. This does not emit machine code.
bool checkReadiness(const ir::Module& module, const TargetDescription& target,
                    ReadinessReport& report);

} // namespace orbit::backend
