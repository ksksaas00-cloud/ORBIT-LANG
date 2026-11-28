#include "orbit/lexer.hpp"
#include "orbit/ast.hpp"
#include "orbit/formatter.hpp"
#include "orbit/module_loader.hpp"
#include "orbit/parser.hpp"
#include "orbit/runtime.hpp"
#include "orbit/asset_engine.hpp"
#include "orbit/semantic.hpp"
#include "orbit/ir/lowering.hpp"
#include "orbit/ir/optimizer.hpp"
#include "orbit/ir/analysis.hpp"
#include "orbit/ir/interpreter.hpp"
#include "orbit/backend/target.hpp"
#include "orbit/backend/readiness.hpp"
#include "orbit/backend/machine_ir.hpp"
#include "orbit/terminal/terminal.hpp"
#include <fstream>
#include <algorithm>
#include <iomanip>
#include <vector>
#include <charconv>
#include <cstddef>
#include <iostream>
#include <sstream>
#include <string>

static void usage() {
    std::cout << "ORBIT LANG 0.7.14-dev REV9.4.2\n"
              << "Usage:\n"
              << "  orbitc                 Start ORBIT TERMINAL\n"
              << "  orbitc shell           Start ORBIT TERMINAL\n"
              << "  orbitc version         Show version\n"
              << "  orbitc tokens <file>   Print lexer tokens\n"
              << "  orbitc ast <file>      Print the public AST as JSON\n"
              << "  orbitc ir <file>       Lower the supported subset to verified ORBIT IR\n"
              << "  orbitc run-ir <file> [--max-instructions N] [--profile]  Execute verified ORBIT IR\n"
              << "  orbitc optimize <file> Optimize IR and print the result\n"
              << "  orbitc ssa <file>       Promote eligible locals to SSA and print IR\n"
              << "  orbitc targets          List supported native target descriptions\n"
              << "  orbitc target-info <triple>  Show target ABI and data layout\n"
              << "  orbitc backend-check <file> <triple>  Check scalar IR backend readiness\n"
              << "  orbitc machine-ir <file> <triple>  Lower verified SSA to Machine IR\n"
              << "  orbitc format <file>   Format source to stdout\n"
              << "  orbitc diagnostics <file> Emit structured diagnostics as JSON\n"
              << "  orbitc check <file>    Check syntax and semantics\n"
              << "  orbitc run <file>      Run a program\n";
}

static void printIrProfile(const orbit::ir::ExecutionResult& result) {
    std::cerr << "\nORBIT IR PROFILE 0.2\n"
              << "  elapsed_ms: " << std::fixed << std::setprecision(3)
              << (static_cast<double>(result.elapsedNanoseconds) / 1'000'000.0) << "\n"
              << "  instructions: " << result.instructionsExecuted << "\n";
    if (result.instructionsExecuted != 0) {
        const double nsPerInstruction = static_cast<double>(result.elapsedNanoseconds) /
                                        static_cast<double>(result.instructionsExecuted);
        std::cerr << "  ns_per_instruction: " << std::setprecision(2) << nsPerInstruction << "\n";
    }

    std::vector<std::pair<std::uint64_t, std::size_t>> hotOpcodes;
    for (std::size_t i = 0; i < result.opcodeCounts.size(); ++i)
        if (result.opcodeCounts[i] != 0) hotOpcodes.emplace_back(result.opcodeCounts[i], i);
    std::sort(hotOpcodes.begin(), hotOpcodes.end(), [](const auto& a, const auto& b) {
        return a.first > b.first;
    });
    std::cerr << "  opcode_counts:\n";
    for (const auto& [count, index] : hotOpcodes)
        std::cerr << "    " << orbit::ir::opcodeName(static_cast<orbit::ir::Opcode>(index))
                  << ": " << count << "\n";

    auto functions = result.functionProfiles;
    std::sort(functions.begin(), functions.end(), [](const auto& a, const auto& b) {
        return a.inclusiveNanoseconds > b.inclusiveNanoseconds;
    });
    std::cerr << "  functions (inclusive time; nested calls overlap):\n";
    for (const auto& function : functions) {
        std::cerr << "    " << function.name
                  << ": calls=" << function.calls
                  << ", instructions=" << function.instructions
                  << ", inclusive_ms=" << std::setprecision(3)
                  << (static_cast<double>(function.inclusiveNanoseconds) / 1'000'000.0)
                  << "\n";
    }
}

int main(int argc, char** argv) {
    if (argc == 1 || (argc == 2 && std::string(argv[1]) == "shell"))
        return orbit::terminal::run(std::cin, std::cout, std::cerr);

    if (argc == 2 && std::string(argv[1]) == "version") {
        std::cout << "orbitc 0.7.14-dev REV9.4.2 (ORBIT TERMINAL 0.5, ORBIT APP ENGINE 0.2, ORBIT GRAPHICS 3D 0.2, ORBIT INPUT 0.2, ORBIT UI 0.1, ORBIT IR 0.4, ORBIT IR OPTIMIZER 0.2, ORBIT SSA 0.1, ORBIT BACKEND FOUNDATION 0.2, ORBIT MACHINE IR 0.1)\n";
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "targets") {
        std::cout << "Supported targets:\n";
        for (const auto& target : orbit::backend::supportedTargets()) std::cout << "  " << target << '\n';
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "target-info") {
        const auto target = orbit::backend::findTarget(argv[2]);
        if (!target) { std::cerr << "error: unsupported target triple '" << argv[2] << "'\n"; return 2; }
        std::cout << "Target: " << target->triple << "\n"
                  << "Object format: " << orbit::backend::objectFormatName(target->objectFormat) << "\n"
                  << "Calling convention: " << orbit::backend::callingConventionName(target->callingConvention) << "\n"
                  << "Pointer: " << target->pointerSize << " bytes, alignment " << target->pointerAlignment << "\n"
                  << "Stack alignment: " << target->stackAlignment << "\n"
                  << "Shadow space: " << target->shadowSpaceSize << "\n"
                  << "Red zone: " << target->redZoneSize << "\n"
                  << "Integer argument registers:";
        for (const auto& reg : target->integerArgumentRegisters) std::cout << " " << reg;
        std::cout << "\nFloating argument registers:";
        for (const auto& reg : target->floatingArgumentRegisters) std::cout << " " << reg;
        std::cout << "\nInteger return registers:";
        for (const auto& reg : target->integerReturnRegisters) std::cout << " " << reg;
        std::cout << "\nFloating return registers:";
        for (const auto& reg : target->floatingReturnRegisters) std::cout << " " << reg;
        std::cout << "\nCaller-saved registers:";
        for (const auto& reg : target->callerSavedRegisters) std::cout << " " << reg;
        std::cout << "\nCallee-saved registers:";
        for (const auto& reg : target->calleeSavedRegisters) std::cout << " " << reg;
        std::cout << "\nObject extension: " << target->objectFileExtension << "\n";
        return 0;
    }
    if (argc == 4 && std::string(argv[1]) == "backend-check") {
        const std::string filename = argv[2];
        const auto target = orbit::backend::findTarget(argv[3]);
        if (!target) { std::cerr << "error: unsupported target triple '" << argv[3] << "'\n"; return 2; }
        orbit::DiagnosticEngine backendDiagnostics;
        std::vector<orbit::Token> backendTokens;
        orbit::ModuleLoader backendLoader(backendDiagnostics);
        if (!backendLoader.load(filename, backendTokens)) { backendDiagnostics.print(std::cerr, filename); return 2; }
        orbit::Parser backendParser(backendTokens, backendDiagnostics);
        if (!backendParser.parse()) { backendDiagnostics.print(std::cerr, filename); return 1; }
        orbit::SemanticAnalyzer backendSemantic(backendTokens, backendDiagnostics);
        if (!backendSemantic.analyze()) { backendDiagnostics.print(std::cerr, filename); return 1; }
        orbit::AstBuilder backendAstBuilder(backendTokens);
        orbit::ir::AstToIRLowering backendLowering(backendTokens, backendDiagnostics);
        orbit::ir::Module backendModule;
        if (!backendLowering.lower(backendAstBuilder.build(), backendModule, filename)) {
            backendDiagnostics.print(std::cerr, filename); return 1;
        }
        orbit::ir::SSAReport ssaReport;
        if (!orbit::ir::promoteAllocasToSSA(backendModule, ssaReport)) {
            for (const auto& problem : ssaReport.errors) std::cerr << "SSA error: " << problem << '\n';
            return 1;
        }
        orbit::ir::OptimizationReport optimizationReport;
        if (!orbit::ir::optimize(backendModule, optimizationReport)) {
            for (const auto& problem : optimizationReport.errors) std::cerr << "Optimizer error: " << problem << '\n';
            return 1;
        }
        orbit::backend::ReadinessReport readiness;
        const bool ready = orbit::backend::checkReadiness(backendModule, *target, readiness);
        std::cout << "Backend readiness for " << target->triple << "\n"
                  << "Functions checked: " << readiness.functionsChecked << "\n"
                  << "Instructions checked: " << readiness.instructionsChecked << "\n"
                  << "Supported instructions: " << readiness.supportedInstructions << "\n"
                  << "SSA: promoted=" << ssaReport.allocasPromoted << ", phi=" << ssaReport.phiNodesInserted << "\n"
                  << "Optimization: folded=" << optimizationReport.constantsFolded
                  << ", removed=" << optimizationReport.instructionsRemoved << "\n";
        for (const auto& warning : readiness.warnings) std::cout << "NOTE: " << warning << '\n';
        for (const auto& error : readiness.errors) std::cout << "BLOCKED: " << error << '\n';
        if (ready) std::cout << "READY: module fits the REV5 current scalar/control-flow contract (no code emitted)\n";
        else std::cout << "NOT READY: resolve the reported unsupported features before code generation\n";
        return ready ? 0 : 1;
    }
    if (argc == 4 && std::string(argv[1]) == "machine-ir") {
        const std::string filename = argv[2];
        const auto target = orbit::backend::findTarget(argv[3]);
        if (!target) { std::cerr << "error: unsupported target triple '" << argv[3] << "\'\n"; return 2; }
        orbit::DiagnosticEngine diagnostics;
        std::vector<orbit::Token> tokens;
        orbit::ModuleLoader loader(diagnostics);
        if (!loader.load(filename, tokens)) { diagnostics.print(std::cerr, filename); return 2; }
        orbit::Parser parser(tokens, diagnostics);
        if (!parser.parse()) { diagnostics.print(std::cerr, filename); return 1; }
        orbit::SemanticAnalyzer semantic(tokens, diagnostics);
        if (!semantic.analyze()) { diagnostics.print(std::cerr, filename); return 1; }
        orbit::AstBuilder astBuilder(tokens);
        orbit::ir::AstToIRLowering lowering(tokens, diagnostics);
        orbit::ir::Module module;
        if (!lowering.lower(astBuilder.build(), module, filename)) { diagnostics.print(std::cerr, filename); return 1; }
        orbit::ir::SSAReport ssa;
        if (!orbit::ir::promoteAllocasToSSA(module, ssa)) { for (const auto& e : ssa.errors) std::cerr << "SSA error: " << e << '\n'; return 1; }
        orbit::ir::OptimizationReport optimization;
        if (!orbit::ir::optimize(module, optimization)) { for (const auto& e : optimization.errors) std::cerr << "Optimizer error: " << e << '\n'; return 1; }
        orbit::backend::ReadinessReport readiness;
        if (!orbit::backend::checkReadiness(module, *target, readiness)) { for (const auto& e : readiness.errors) std::cerr << "BLOCKED: " << e << '\n'; return 1; }
        orbit::backend::MachineModule machine;
        orbit::backend::MachineLoweringReport machineReport;
        if (!orbit::backend::lowerToMachineIR(module, *target, machine, machineReport)) { for (const auto& e : machineReport.errors) std::cerr << "Machine IR error: " << e << '\n'; return 1; }
        std::cout << "Machine IR: functions=" << machineReport.functionsLowered << ", instructions=" << machineReport.instructionsLowered
                  << ", phi-eliminated=" << machineReport.phiNodesEliminated << ", edges-split=" << machineReport.edgesSplit
                  << ", virtual-registers=" << machineReport.virtualRegisters << "\n";
        std::cout << "NOTE: Machine IR is an intermediate stage; no x86-64 machine code or object file is emitted yet.\n";
        orbit::backend::dumpMachineIR(machine, std::cout);
        for (const auto& function : machine.functions) {
            orbit::backend::RegisterAllocation allocation;
            orbit::backend::RegisterAllocationReport allocationReport;
            if (!orbit::backend::allocateRegisters(function, *target, allocation, allocationReport)) {
                for (const auto& error : allocationReport.errors) std::cerr << "Register allocation error: " << error << '\n';
                return 1;
            }
            std::cout << "Register allocation @" << function.name << ": physical=" << allocationReport.physicalAssignments
                      << ", spills=" << allocationReport.spilledRegisters << ", spill-area=" << allocation.spillAreaSize << " bytes\n";
            for (const auto& assignment : allocation.assignments) {
                std::cout << "  %v" << assignment.reg << " -> ";
                if (assignment.spilled) std::cout << "[spill+" << assignment.stackOffset << "]\n";
                else std::cout << assignment.physicalRegister << '\n';
            }
            if (!allocation.usedCalleeSavedRegisters.empty()) {
                std::cout << "  callee-saved:";
                for (const auto& reg : allocation.usedCalleeSavedRegisters) std::cout << " " << reg;
                std::cout << '\n';
            }
        }
        return 0;
    }
    if (argc < 3) { usage(); return 1; }

    const std::string command = argv[1];
    const std::string filename = argv[2];
    if (command != "tokens" && command != "ast" && command != "format" && command != "diagnostics" && command != "check" && command != "ir" && command != "run-ir" && command != "optimize" && command != "ssa" && command != "run") {
        usage();
        return 1;
    }

    std::size_t maxIrInstructions = 1'000'000;
    bool profileIr = false;
    if (command != "run-ir" && argc != 3) { usage(); return 1; }
    for (int i = 3; i < argc; ++i) {
        const std::string option = argv[i];
        if (command == "run-ir" && option == "--profile") {
            profileIr = true;
        } else if (command == "run-ir" && option == "--max-instructions" && i + 1 < argc) {
            const std::string value = argv[++i];
            std::size_t parsed = 0;
            const auto conversion = std::from_chars(value.data(), value.data() + value.size(), parsed);
            if (conversion.ec != std::errc{} || conversion.ptr != value.data() + value.size() || parsed == 0) {
                std::cerr << "error: --max-instructions requires a positive integer\n";
                return 2;
            }
            maxIrInstructions = parsed;
        } else {
            std::cerr << "error: unknown or incomplete run-ir option: " << option << '\n';
            return 2;
        }
    }

    orbit::DiagnosticEngine diagnostics;
    if (command == "format") {
        std::ifstream input(filename, std::ios::binary);
        if (!input) { std::cerr << "error: could not open source file: " << filename << "\n"; return 2; }
        std::ostringstream sourceBuffer; sourceBuffer << input.rdbuf();
        const std::string source = sourceBuffer.str();
        orbit::Lexer lexer(source, diagnostics, filename);
        const auto tokens = lexer.scanTokens();
        if (diagnostics.hasErrors()) { diagnostics.print(std::cerr, filename); return 1; }
        std::cout << orbit::formatSource(source, tokens);
        return 0;
    }
    std::vector<orbit::Token> tokens;
    orbit::ModuleLoader moduleLoader(diagnostics);
    if (!moduleLoader.load(filename, tokens)) {
        if (command == "diagnostics") { diagnostics.writeJson(std::cout); return 0; }
        diagnostics.print(std::cerr, filename);
        return 2;
    }

    if (!diagnostics.hasErrors() && command == "tokens") {
        for (const auto& token : tokens) {
            std::cout << token.location.line << ":" << token.location.column << "  "
                      << orbit::tokenKindName(token.kind)
                      << (token.lexeme.empty() ? "" : "  " + token.lexeme) << "\n";
        }
    } else if (!diagnostics.hasErrors()) {
        orbit::Parser parser(tokens, diagnostics);
        if (parser.parse()) {
            if (command == "ast") {
                orbit::AstBuilder builder(tokens);
                orbit::writeAstJson(builder.build(), tokens, std::cout);
                std::cout << "\n";
            } else {
                orbit::SemanticAnalyzer semantic(tokens, diagnostics);
                if (semantic.analyze()) {
                    if (command == "check") {
                        std::cout << "OK: syntax and semantic checks passed (ORBIT 0.7.14-dev REV9.4.2)\n";
                    } else if (command == "ir" || command == "run-ir" || command == "optimize" || command == "ssa") {
                        orbit::AstBuilder astBuilder(tokens);
                        const auto ast = astBuilder.build();
                        orbit::ir::AstToIRLowering lowering(tokens, diagnostics);
                        orbit::ir::Module module;
                        if (lowering.lower(ast, module, filename)) {
                            if (command == "run-ir") {
                                orbit::ir::ExecutionOptions options;
                                options.output = &std::cout;
                                options.maxInstructions = maxIrInstructions;
                                options.collectProfile = profileIr;
#ifdef ORBIT_BUILD_FULL_RUNTIME
                                orbit::GraphicsRuntime graphics;
                                orbit::AssetEngine assets;
                                options.graphics = &graphics;
                                options.assets = &assets;
#endif
                                orbit::ir::Interpreter irInterpreter(options);
                                const auto result = irInterpreter.run(module);
                                if (profileIr) printIrProfile(result);
                                if (!result.success) {
                                    std::cerr << "IR runtime error";
                                    if (!result.function.empty()) std::cerr << " in " << result.function;
                                    if (!result.block.empty()) std::cerr << "::" << result.block;
                                    if (result.location.line > 0) std::cerr << " at " << result.location.sourceFile << ':' << result.location.line << ':' << result.location.column;
                                    std::cerr << ": " << result.error << '\n';
                                    std::cerr << "IR instructions executed: " << result.instructionsExecuted << '\n';
                                    return 1;
                                }
                            } else if (command == "ssa") {
                                orbit::ir::SSAReport report;
                                if (!orbit::ir::promoteAllocasToSSA(module, report)) {
                                    for (const auto& problem : report.errors) std::cerr << "IR SSA error: " << problem << '\n';
                                    return 1;
                                }
                                std::cout << "SSA: allocas=" << report.allocasPromoted
                                          << ", phi=" << report.phiNodesInserted
                                          << ", loads=" << report.loadsRemoved
                                          << ", stores=" << report.storesRemoved << '\n';
                            } else if (command == "optimize") {
                                orbit::ir::OptimizationReport report;
                                if (!orbit::ir::optimize(module, report)) {
                                    for (const auto& problem : report.errors) std::cerr << "IR optimizer error: " << problem << '\n';
                                    return 1;
                                }
                                std::cout << "Optimization: folded=" << report.constantsFolded
                                          << ", branches=" << report.branchesSimplified
                                          << ", removed=" << report.instructionsRemoved << '\n';
                            }
                            if (command != "run-ir") orbit::ir::dump(module, std::cout);
                        }
                    } else {
                        // The interpreter remains the default execution path in REV14.2.
                        orbit::Interpreter interpreter(tokens, diagnostics, std::cout);
                        if (!interpreter.run()) {
                            if (diagnostics.hasErrors()) diagnostics.print(std::cerr, filename);
                            return 1;
                        }
                    }
                }
            }
        }
    }

    if (command == "diagnostics") {
        diagnostics.writeJson(std::cout);
        return 0;
    }
    if (diagnostics.hasErrors()) {
        diagnostics.print(std::cerr, filename);
        return 1;
    }
    return 0;
}
