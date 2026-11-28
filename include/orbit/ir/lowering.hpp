#pragma once

#include "orbit/ast.hpp"
#include "orbit/diagnostic.hpp"
#include "orbit/ir/ir.hpp"
#include "orbit/token.hpp"

#include <optional>
#include <string>
#include <vector>

namespace orbit::ir {

// REV13 deliberately lowers a small, explicit language subset. Unsupported
// constructs are diagnosed instead of being approximated in the IR.
class AstToIRLowering {
public:
    AstToIRLowering(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics);

    // The input must have passed Parser and SemanticAnalyzer. On failure,
    // output is left empty and diagnostics identify the unsupported construct.
    bool lower(const AstNode& program, Module& output,
               std::string moduleName = "orbit.module");

private:
    const std::vector<Token>& tokens_;
    DiagnosticEngine& diagnostics_;
};

} // namespace orbit::ir
