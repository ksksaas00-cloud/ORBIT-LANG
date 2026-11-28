#pragma once

#include "orbit/ir/ir.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace orbit::ir {

struct OptimizationReport {
    std::size_t constantsFolded{0};
    std::size_t branchesSimplified{0};
    std::size_t instructionsRemoved{0};
    std::vector<std::string> errors;
};

// Conservative, semantics-preserving IR optimization. The input module is
// verified before and after optimization; on failure it is left unchanged.
bool optimize(Module& module, OptimizationReport& report);

} // namespace orbit::ir
