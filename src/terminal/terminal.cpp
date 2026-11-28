#include "orbit/terminal/terminal.hpp"
#include "orbit/app_engine.hpp"
#include "orbit/ast.hpp"
#include "orbit/ir/lowering.hpp"
#include "orbit/ir/optimizer.hpp"
#include "orbit/ir/analysis.hpp"
#include "orbit/ir/interpreter.hpp"
#include "orbit/backend/target.hpp"
#include "orbit/backend/readiness.hpp"
#include "orbit/backend/machine_ir.hpp"
#include "orbit/diagnostic.hpp"
#include "orbit/lexer.hpp"
#include "orbit/module_loader.hpp"
#include "orbit/parser.hpp"
#include "orbit/runtime.hpp"
#include "orbit/asset_engine.hpp"
#include "orbit/semantic.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <ctime>

namespace orbit::terminal {
namespace fs = std::filesystem;

static std::string readFile(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return {};
    std::ostringstream data;
    data << file.rdbuf();
    return data.str();
}

static bool executeSource(const std::string& source, const std::string& label,
                          std::ostream& output, std::ostream& errors, bool runProgram) {
    DiagnosticEngine diagnostics;
    Lexer lexer(source, diagnostics);
    const auto tokens = lexer.scanTokens();
    if (!diagnostics.hasErrors()) {
        Parser parser(tokens, diagnostics);
        if (parser.parse()) {
            SemanticAnalyzer semantic(tokens, diagnostics);
            if (semantic.analyze() && runProgram) {
                Interpreter interpreter(tokens, diagnostics, output);
                if (!interpreter.run()) {
                    if (diagnostics.hasErrors()) diagnostics.print(errors, label);
                    return false;
                }
            }
        }
    }
    if (diagnostics.hasErrors()) {
        diagnostics.print(errors, label);
        return false;
    }
    return true;
}

static void showHelp(std::ostream& out) {
    out << "ORBIT TERMINAL 0.5 — commands\n"
        << "  help                       Show this help\n"
        << "  version                    Show version information\n"
        << "  clear                      Clear the terminal\n"
        << "  pwd                        Print current directory\n"
        << "  dir | ls                   List files and folders\n"
        << "  cd <folder>                Change current directory\n"
        << "  new file <name.orb>        Create a file and enter the editor\n"
        << "  new project <name>         Create an ORBIT project\n"
        << "  edit <file>                Edit a file in the line editor\n"
        << "  append <file>              Append text to a file\n"
        << "  run <file.orb>             Run a program with the source interpreter\n"
        << "  run-ir <file.orb>          Run a program through ORBIT IR\n"
        << "  check <file.orb>           Check syntax and semantics\n"
        << "  compiler version           Show compiler components\n"
        << "  compiler targets           List supported native target descriptions\n"
        << "  compiler target-info <triple>  Show target ABI details\n"
        << "  compiler backend-check <file> <triple>  Check scalar backend readiness\n"
        << "  compiler machine-ir <file> <triple>  Lower verified SSA to Machine IR\n"
        << "  compiler ir <file.orb>     Lower source to verified ORBIT IR\n"
        << "  compiler run-ir <file>     Execute the verified ORBIT IR path\n"
        << "  compiler optimize <file>   Optimize IR and print the result\n"
        << "  compiler ssa <file.orb>    Promote eligible locals to SSA and print IR\n"
        << "  tokens <file.orb>          Print lexer tokens\n"
        << "  eval <expression>          Evaluate one expression\n"
        << "  mkdir <folder>             Create a folder (alias: md)\n"
        << "  touch <file>               Create an empty file\n"
        << "  cat <file>                 Print a text file (alias: type)\n"
        << "  copy <src> <dst>           Copy a file (alias: cp)\n"
        << "  move <src> <dst>           Move/rename a file (alias: mv)\n"
        << "  rm <file>                  Remove a file (alias: del)\n"
        << "  tree [folder]              Show a folder tree\n"
        << "  find <name>                Find files by exact name\n"
        << "  stat <path>                Show path information\n"
        << "  echo <text>                Print text\n"
        << "  date | time                Show local date or time\n"
        << "  history                    Show this session command history\n"
        << "  ai                         Start the ORBIT AI .orb application\n"
        << "  app ...                    Manage ORBIT applications\n"
        << "  app create <id>            Create an ORBIT application\n"
        << "  app list                   List discovered applications\n"
        << "  app info <id>              Show application metadata\n"
        << "  app validate <id>          Validate an application package\n"
        << "  app run <id>               Run an application entry point\n"
        << "  exit | quit                Leave ORBIT TERMINAL\n\n"
        << "Language strings: upper, lower, trim, trim_start, trim_end, replace, split, join, substring, char_at, index_of, last_index_of, count, repeat\n"
        << "Array tools: array_sort, array_find, array_map, array_filter\n"
        << "Filesystem: list_dir, read_lines, write_lines, is_file, copy_file, rename_path\n"
        << "Path tools: path_join, path_absolute, path_normalize, path_filename, path_stem, path_extension, path_parent\n"
        << "Character tests: is_ascii, is_alpha, is_digit, is_alnum, is_whitespace\n"
        << "Editor: enter .save on a line to save, or .cancel to discard.\n";
}

static bool editFile(const fs::path& path, std::istream& in, std::ostream& out,
                     std::ostream& err, bool append) {
    if (path.empty()) { err << "error: file name is required\n"; return false; }
    if (!path.parent_path().empty()) {
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        if (ec) { err << "error: " << ec.message() << '\n'; return false; }
    }
    std::string initial;
    if (append) {
        if (!fs::exists(path)) { err << "error: file does not exist: " << path.string() << '\n'; return false; }
    } else if (fs::exists(path)) {
        initial = readFile(path);
    }
    out << "[ORBIT EDITOR] " << path.string() << "\n"
        << "Enter source text. A line containing .save writes the file; .cancel discards changes.\n"
        << "----------------------------------------\n";
    if (!initial.empty()) out << initial;
    std::string content;
    std::string line;
    while (std::getline(in, line)) {
        if (line == ".save") {
            std::ofstream file(path, append ? (std::ios::binary | std::ios::app) : (std::ios::binary | std::ios::trunc));
            if (!file) { err << "error: cannot write " << path.string() << '\n'; return false; }
            if (!append) file << initial;
            file << content;
            out << "saved: " << path.string() << '\n';
            return true;
        }
        if (line == ".cancel") { out << "edit cancelled\n"; return false; }
        if (line == ".clear") { initial.clear(); content.clear(); out << "buffer cleared\n"; continue; }
        content += line;
        content += '\n';
    }
    err << "editor closed before .save; changes were not written\n";
    return false;
}

static bool createProject(const std::string& name, std::ostream& out, std::ostream& err) {
    if (name.empty()) { err << "error: project name is required\n"; return false; }
    const fs::path root(name);
    std::error_code ec;
    if (fs::exists(root)) { err << "error: path already exists: " << root.string() << '\n'; return false; }
    fs::create_directories(root / "src", ec);
    if (ec) { err << "error: " << ec.message() << '\n'; return false; }
    fs::create_directories(root / "assets", ec);
    if (ec) { err << "error: " << ec.message() << '\n'; return false; }
    std::ofstream mainFile(root / "main.orb", std::ios::binary);
    mainFile << "// ORBIT LANG 0.7 project\n\nfn main() -> int {\n    print(\"Hello from ORBIT LANG 0.7!\");\n    return 0;\n}\n";
    std::ofstream readme(root / "README.md", std::ios::binary);
    readme << "# " << name << "\n\nCreated with ORBIT TERMINAL 0.1.\n\nRun with `orbitc run main.orb`.\n";
    if (!mainFile || !readme) { err << "error: could not write project files\n"; return false; }
    out << "created project: " << root.string() << '\n'
        << "  main.orb\n  README.md\n  src/\n  assets/\n";
    return true;
}

static bool processFileCommand(const std::string& command, const fs::path& file,
                               std::ostream& out, std::ostream& err) {
    if (file.empty()) { err << "error: file name is required\n"; return false; }
    if (!fs::exists(file)) { err << "error: cannot open file '" << file.string() << "'\n"; return false; }
    DiagnosticEngine diagnostics;
    std::vector<Token> tokens;
    ModuleLoader moduleLoader(diagnostics);
    if (!moduleLoader.load(file, tokens)) {
        diagnostics.print(err, file.string());
        return false;
    }
    if (command == "tokens" && !diagnostics.hasErrors()) {
        for (const auto& token : tokens)
            out << token.location.line << ':' << token.location.column << "  "
                << tokenKindName(token.kind)
                << (token.lexeme.empty() ? "" : "  " + token.lexeme) << '\n';
        return true;
    }
    if (!diagnostics.hasErrors()) {
        Parser parser(tokens, diagnostics);
        if (parser.parse()) {
            SemanticAnalyzer semantic(tokens, diagnostics);
            if (semantic.analyze()) {
                if (command == "check") out << "OK: syntax and semantic checks passed\n";
                else {
                    Interpreter interpreter(tokens, diagnostics, out);
                    if (!interpreter.run()) {
                        if (diagnostics.hasErrors()) diagnostics.print(err, file.string());
                        return false;
                    }
                }
            }
        }
    }
    if (diagnostics.hasErrors()) { diagnostics.print(err, file.string()); return false; }
    return true;
}

// Run an application with its package directory as the working directory.
// This makes paths such as "assets/wall.orbasset" and "data/level.orbdata"
// resolve consistently when the app is launched from ORBIT TERMINAL.
class WorkingDirectoryGuard {
public:
    bool enter(const fs::path& directory, std::string& error) {
        std::error_code ec;
        original_ = fs::current_path(ec);
        if (ec) {
            error = "cannot read current working directory: " + ec.message();
            return false;
        }
        const fs::path absoluteDirectory = fs::absolute(directory, ec).lexically_normal();
        if (ec) {
            error = "cannot resolve application directory: " + ec.message();
            return false;
        }
        fs::current_path(absoluteDirectory, ec);
        if (ec) {
            error = "cannot enter application directory '" + absoluteDirectory.string() + "': " + ec.message();
            return false;
        }
        active_ = true;
        return true;
    }

    bool restore(std::string& error) {
        if (!active_) return true;
        std::error_code ec;
        fs::current_path(original_, ec);
        if (ec) {
            error = "could not restore terminal working directory: " + ec.message();
            return false;
        }
        active_ = false;
        return true;
    }

    ~WorkingDirectoryGuard() {
        if (active_) {
            std::error_code ignored;
            fs::current_path(original_, ignored);
        }
    }

private:
    fs::path original_;
    bool active_{false};
};

static bool processCompilerCommand(const std::string& action, const fs::path& file,
                                   const std::string& targetTriple,
                                   std::ostream& out, std::ostream& err) {
    if (action == "version") {
        out << "ORBIT LANG 0.7.14-dev REV9.4.2\nORBIT TERMINAL 0.5\nORBIT IR 0.4\nORBIT IR OPTIMIZER 0.2\nORBIT SSA 0.1\nORBIT BACKEND FOUNDATION 0.2\nORBIT MACHINE IR 0.1\nNative code generation is not implemented yet\n";
        return true;
    }
    if (action == "targets") {
        out << "Supported target descriptions:\n";
        for (const auto& target : backend::supportedTargets()) out << "  " << target << '\n';
        out << "These are ABI/target descriptions; native code generation is not implemented yet.\n";
        return true;
    }
    if (action == "target-info") {
        const auto target = backend::findTarget(targetTriple);
        if (!target) { err << "error: unsupported target triple '" << targetTriple << "'\n"; return false; }
        out << "Target: " << target->triple << "\n"
            << "Object format: " << backend::objectFormatName(target->objectFormat) << "\n"
            << "Calling convention: " << backend::callingConventionName(target->callingConvention) << "\n"
            << "Pointer: " << target->pointerSize << " bytes\n"
            << "Stack alignment: " << target->stackAlignment << "\n"
            << "Shadow space: " << target->shadowSpaceSize << "\n"
            << "Red zone: " << target->redZoneSize << "\n";
        return true;
    }
    if (action != "ir" && action != "run-ir" && action != "optimize" && action != "ssa" && action != "backend-check" && action != "machine-ir") {
        err << "usage: compiler version | compiler targets | compiler target-info <triple> | compiler backend-check <file> <triple> | compiler machine-ir <file> <triple> | compiler ir <file> | compiler run-ir <file> | compiler optimize <file> | compiler ssa <file>\n";
        return false;
    }
    if (file.empty()) { err << "error: source file is required\n"; return false; }
    std::optional<backend::TargetDescription> selectedTarget;
    if (action == "backend-check" || action == "machine-ir") {
        selectedTarget = backend::findTarget(targetTriple);
        if (!selectedTarget) { err << "error: unsupported target triple '" << targetTriple << "'\n"; return false; }
    }
    DiagnosticEngine diagnostics;
    std::vector<Token> tokens;
    ModuleLoader loader(diagnostics);
    if (!loader.load(file, tokens)) { diagnostics.print(err, file.string()); return false; }
    Parser parser(tokens, diagnostics);
    if (!parser.parse()) { diagnostics.print(err, file.string()); return false; }
    SemanticAnalyzer semantic(tokens, diagnostics);
    if (!semantic.analyze()) { diagnostics.print(err, file.string()); return false; }
    AstBuilder astBuilder(tokens);
    const auto ast = astBuilder.build();
    ir::AstToIRLowering lowering(tokens, diagnostics);
    ir::Module module;
    if (!lowering.lower(ast, module, file.string())) { diagnostics.print(err, file.string()); return false; }
    if (action == "run-ir") {
        ir::ExecutionOptions options;
        options.output = &out;
#ifdef ORBIT_BUILD_FULL_RUNTIME
        GraphicsRuntime graphics;
        AssetEngine assets;
        options.graphics = &graphics;
        options.assets = &assets;
#endif
        ir::Interpreter interpreter(options);
        const auto result = interpreter.run(module);
        if (!result.success) {
            err << "IR runtime error";
            if (!result.function.empty()) err << " in " << result.function;
            if (!result.block.empty()) err << "::" << result.block;
            if (!result.location.sourceFile.empty()) err << " at " << result.location.sourceFile << ':' << result.location.line << ':' << result.location.column;
            err << ": " << result.error << '\n';
            return false;
        }
        return true;
    }
    if (action == "ssa") {
        ir::SSAReport report;
        if (!ir::promoteAllocasToSSA(module, report)) {
            for (const auto& problem : report.errors) err << "IR SSA error: " << problem << '\n';
            return false;
        }
        out << "SSA: allocas=" << report.allocasPromoted
            << ", phi=" << report.phiNodesInserted
            << ", loads=" << report.loadsRemoved
            << ", stores=" << report.storesRemoved << "\n";
    } else if (action == "optimize") {
        ir::OptimizationReport report;
        if (!ir::optimize(module, report)) {
            for (const auto& problem : report.errors) err << "IR optimizer error: " << problem << '\n';
            return false;
        }
        out << "Optimization: folded=" << report.constantsFolded
            << ", branches=" << report.branchesSimplified
            << ", removed=" << report.instructionsRemoved << "\n";
    } else if (action == "backend-check") {
        ir::SSAReport ssaReport;
        if (!ir::promoteAllocasToSSA(module, ssaReport)) {
            for (const auto& problem : ssaReport.errors) err << "SSA error: " << problem << '\n';
            return false;
        }
        ir::OptimizationReport optimizationReport;
        if (!ir::optimize(module, optimizationReport)) {
            for (const auto& problem : optimizationReport.errors) err << "IR optimizer error: " << problem << '\n';
            return false;
        }
        backend::ReadinessReport readiness;
        const bool ready = backend::checkReadiness(module, *selectedTarget, readiness);
        out << "Backend readiness for " << selectedTarget->triple << "\n"
            << "Functions checked: " << readiness.functionsChecked << "\n"
            << "Instructions checked: " << readiness.instructionsChecked << "\n";
        for (const auto& note : readiness.warnings) out << "NOTE: " << note << '\n';
        for (const auto& problem : readiness.errors) out << "BLOCKED: " << problem << '\n';
        out << (ready ? "READY: scalar/control-flow contract only; no code emitted\n"
                      : "NOT READY: unsupported features remain\n");
        return ready;
    } else if (action == "machine-ir") {
        ir::SSAReport ssaReport;
        if (!ir::promoteAllocasToSSA(module, ssaReport)) {
            for (const auto& problem : ssaReport.errors) err << "SSA error: " << problem << '\n';
            return false;
        }
        ir::OptimizationReport optimizationReport;
        if (!ir::optimize(module, optimizationReport)) {
            for (const auto& problem : optimizationReport.errors) err << "IR optimizer error: " << problem << '\n';
            return false;
        }
        backend::ReadinessReport readiness;
        if (!backend::checkReadiness(module, *selectedTarget, readiness)) {
            for (const auto& problem : readiness.errors) err << "BLOCKED: " << problem << '\n';
            return false;
        }
        backend::MachineModule machine;
        backend::MachineLoweringReport machineReport;
        if (!backend::lowerToMachineIR(module, *selectedTarget, machine, machineReport)) {
            for (const auto& problem : machineReport.errors) err << "Machine IR error: " << problem << '\n';
            return false;
        }
        out << "Machine IR: functions=" << machineReport.functionsLowered
            << ", instructions=" << machineReport.instructionsLowered
            << ", phi-eliminated=" << machineReport.phiNodesEliminated
            << ", edges-split=" << machineReport.edgesSplit
            << ", virtual-registers=" << machineReport.virtualRegisters << '\n';
        out << "NOTE: Machine IR only; no native machine code or object file emitted.\n";
        backend::dumpMachineIR(machine, out);
        for (const auto& function : machine.functions) {
            backend::RegisterAllocation allocation;
            backend::RegisterAllocationReport allocationReport;
            if (!backend::allocateRegisters(function, *selectedTarget, allocation, allocationReport)) {
                for (const auto& problem : allocationReport.errors) err << "Register allocation error: " << problem << '\n';
                return false;
            }
            out << "Register allocation @" << function.name << ": physical=" << allocationReport.physicalAssignments
                << ", spills=" << allocationReport.spilledRegisters << ", spill-area=" << allocation.spillAreaSize << " bytes\n";
            for (const auto& assignment : allocation.assignments) {
                out << "  %v" << assignment.reg << " -> ";
                if (assignment.spilled) out << "[spill+" << assignment.stackOffset << "]\n";
                else out << assignment.physicalRegister << '\n';
            }
            if (!allocation.usedCalleeSavedRegisters.empty()) {
                out << "  callee-saved:";
                for (const auto& reg : allocation.usedCalleeSavedRegisters) out << " " << reg;
                out << '\n';
            }
        }
        return true;
    }
    ir::dump(module, out);
    return true;
}

static bool processAppCommand(const app::AppManifest& manifest,
                              std::ostream& out, std::ostream& err) {
    WorkingDirectoryGuard workingDirectory;
    std::string problem;
    if (!workingDirectory.enter(manifest.directory, problem)) {
        err << "error: " << problem << '\n';
        return false;
    }

    const bool executed = processFileCommand("run", fs::path(manifest.entry), out, err);
    if (!workingDirectory.restore(problem)) {
        err << "warning: " << problem << '\n';
        return false;
    }
    return executed;
}

int run(std::istream& input, std::ostream& output, std::ostream& errors) {
    output << "  ____  ____  ____ ___ _____\n"
           << " / __ \\/ __ \\/ __// _ \\_  _/\n"
           << "/ /_/ / /_/ /\\ \\ / ___/ / /\n"
           << "/_____/\\____/___//_/    /_/\n\n"
           << "ORBIT LANG 0.7.14-dev REV9.4.2\nORBIT TERMINAL 0.5\nORBIT APP ENGINE 0.2\nORBIT GRAPHICS 3D 0.2\nORBIT INPUT 0.2\nORBIT IR 0.4\nORBIT IR OPTIMIZER 0.2\nORBIT SSA 0.1\nORBIT BACKEND FOUNDATION 0.2\nORBIT MACHINE IR 0.1\nORBIT LANG CORE 0.7.14\n"
           << "Type 'help' for commands.\n\n";
    std::string line;
    std::vector<std::string> history;
    while (true) {
        output << "orbit> " << std::flush;
        if (!std::getline(input, line)) break;
        if (line.empty()) continue;
        history.push_back(line);
        std::istringstream args(line);
        std::string command;
        args >> command;
        if (command == "exit" || command == "quit") break;
        if (command == "history") { for (std::size_t i=0;i<history.size();++i) output << (i+1) << "  " << history[i] << '\n'; continue; }
        if (command == "about") { output << "ORBIT LANG 0.7.14-dev REV9.4.2\nA native language and application ecosystem.\n"; continue; }
        if (command == "echo") { std::string text; std::getline(args,text); const auto first=text.find_first_not_of(" \t"); if(first!=std::string::npos) text.erase(0,first); output << text << '\n'; continue; }
        if (command == "date" || command == "time") {
            const auto now=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
            std::tm local{};
#ifdef _WIN32
            localtime_s(&local,&now);
#else
            localtime_r(&now,&local);
#endif
            output << std::put_time(&local,command=="date"?"%Y-%m-%d":"%H:%M:%S") << '\n'; continue;
        }
        if (command == "help") { showHelp(output); continue; }
        if (command == "compiler") {
            std::string action, filename, targetTriple; args >> action;
            if (action == "ir" || action == "run-ir" || action == "optimize" || action == "ssa") args >> std::quoted(filename);
            else if (action == "target-info") args >> targetTriple;
            else if (action == "backend-check" || action == "machine-ir") args >> std::quoted(filename) >> targetTriple;
            processCompilerCommand(action, filename, targetTriple, output, errors);
            continue;
        }
        if (command == "version" || command == "ver") { output << "ORBIT LANG 0.7.14-dev REV9.4.2 | ORBIT TERMINAL 0.5 | ORBIT APP ENGINE 0.2 | ORBIT GRAPHICS 3D 0.2\nORBIT INPUT 0.2\nORBIT IR 0.4\nORBIT IR OPTIMIZER 0.2\nORBIT SSA 0.1\nORBIT BACKEND FOUNDATION 0.2\nORBIT MACHINE IR 0.1\nORBIT LANG CORE 0.7.14\n"; continue; }
        if (command == "clear" || command == "cls") { output << "\x1B[2J\x1B[H"; continue; }
        if (command == "pwd" || command == "cwd") { output << fs::current_path().string() << '\n'; continue; }
        if (command == "dir" || command == "ls") {
            std::error_code ec;
            for (const auto& entry : fs::directory_iterator(fs::current_path(), ec))
                output << (entry.is_directory() ? "[DIR]  " : "[FILE] ") << entry.path().filename().string() << '\n';
            if (ec) errors << "error: " << ec.message() << '\n';
            continue;
        }
        if (command == "mkdir" || command == "md") {
            std::string path; args >> std::quoted(path); std::error_code ec;
            if(path.empty()) errors << "usage: mkdir <folder>\n";
            else if(fs::create_directories(path,ec)) output << "created: " << path << '\n';
            else if(!ec) errors << "already exists: " << path << '\n'; else errors << "error: " << ec.message() << '\n';
            continue;
        }
        if (command == "touch") {
            std::string path; args >> std::quoted(path); if(path.empty()){errors << "usage: touch <file>\n";continue;}
            std::ofstream f(path,std::ios::binary|std::ios::app); if(f) output << "created: " << path << '\n'; else errors << "error: cannot create " << path << '\n'; continue;
        }
        if (command == "cat" || command == "type") {
            std::string path; args >> std::quoted(path); if(path.empty()){errors << "usage: cat <file>\n";continue;}
            std::ifstream f(path,std::ios::binary); if(!f){errors << "error: cannot open " << path << '\n';continue;} output << f.rdbuf(); if(!f.eof()) output << '\n'; continue;
        }
        if (command == "copy" || command == "cp" || command == "move" || command == "mv") {
            std::string src,dst; args >> std::quoted(src) >> std::quoted(dst);
            if(src.empty()||dst.empty()){errors << "usage: " << command << " <source> <destination>\n";continue;}
            std::error_code ec;
            if(command=="copy"||command=="cp") fs::copy_file(src,dst,fs::copy_options::overwrite_existing,ec);
            else fs::rename(src,dst,ec);
            if(ec) errors << "error: " << ec.message() << '\n'; else output << (command=="copy"||command=="cp"?"copied: ":"moved: ") << dst << '\n'; continue;
        }
        if (command == "rm" || command == "del" || command == "remove") {
            std::string path; args >> std::quoted(path); if(path.empty()){errors << "usage: rm <file>\n";continue;}
            std::error_code ec; if(fs::is_directory(path,ec)){errors << "refusing to remove a directory; use a file path\n";continue;}
            if(fs::remove(path,ec)) output << "removed: " << path << '\n'; else errors << "error: " << (ec?ec.message():"file not found") << '\n'; continue;
        }
        if (command == "rmdir") {
            std::string path; args >> std::quoted(path); if(path.empty()){errors << "usage: rmdir <empty-folder>\n";continue;}
            std::error_code ec; if(fs::remove(path,ec)) output << "removed folder: " << path << '\n'; else errors << "error: " << (ec?ec.message():"folder is not empty or does not exist") << '\n'; continue;
        }
        if (command == "stat") {
            std::string path; args >> std::quoted(path); if(path.empty()){errors << "usage: stat <path>\n";continue;}
            std::error_code ec; auto st=fs::status(path,ec); if(ec){errors << "error: " << ec.message() << '\n';continue;}
            output << "Path: " << fs::absolute(path).string() << "\nType: " << (fs::is_directory(st)?"directory":fs::is_regular_file(st)?"file":"other") << "\nExists: " << (fs::exists(st)?"yes":"no") << '\n';
            if(fs::is_regular_file(st)){auto size=fs::file_size(path,ec);if(!ec)output<<"Size: "<<size<<" bytes\n";} continue;
        }
        if (command == "tree") {
            std::string path; args >> std::quoted(path); if(path.empty()) path=".";
            std::error_code ec; if(!fs::exists(path,ec)){errors << "error: path not found\n";continue;}
            output << path << '\n'; std::size_t shown=0;
            for(fs::recursive_directory_iterator it(path,fs::directory_options::skip_permission_denied,ec),end;it!=end&&!ec&&shown<300;it.increment(ec)){
                auto depth=it.depth(); if(depth>4){it.disable_recursion_pending();continue;}
                output << std::string(static_cast<std::size_t>(depth+1)*2,' ') << (it->is_directory(ec)?"[+] ":"- ") << it->path().filename().string() << '\n'; ++shown;
            }
            if(shown>=300) output << "... output limited to 300 entries\n";
            if(ec) errors << "warning: " << ec.message() << '\n';
            continue;
        }
        if (command == "find" || command == "search") {
            std::string name; args >> std::quoted(name); if(name.empty()){errors << "usage: find <file-name>\n";continue;}
            std::error_code ec; std::size_t found=0;
            for(fs::recursive_directory_iterator it(fs::current_path(),fs::directory_options::skip_permission_denied,ec),end;it!=end&&!ec&&found<200;it.increment(ec))
                if(it->path().filename()==name){output<<it->path().string()<<'\n';++found;}
            if(!found) output << "no matches\n";
            if(ec) errors << "warning: " << ec.message() << '\n';
            continue;
        }
        if (command == "cd") {
            std::string path; args >> std::quoted(path);
            if (path.empty()) { errors << "usage: cd <folder>\n"; continue; }
            std::error_code ec; fs::current_path(path, ec);
            if (ec) errors << "error: " << ec.message() << '\n';
            continue;
        }
        if (command == "new") {
            std::string kind, name; args >> kind >> std::quoted(name);
            if (kind == "file") editFile(name, input, output, errors, false);
            else if (kind == "project") createProject(name, output, errors);
            else errors << "usage: new file <name> | new project <name>\n";
            continue;
        }
        if (command == "edit" || command == "append") {
            std::string name; args >> std::quoted(name);
            if (name.empty()) errors << "usage: " << command << " <file>\n";
            else editFile(name, input, output, errors, command == "append");
            continue;
        }
        if (command == "run-ir") {
            std::string name; args >> std::quoted(name);
            if (name.empty()) errors << "usage: run-ir <file.orb>\n";
            else processCompilerCommand("run-ir", name, {}, output, errors);
            continue;
        }
        if (command == "run" || command == "check" || command == "tokens") {
            std::string name; args >> std::quoted(name);
            processFileCommand(command, name, output, errors);
            continue;
        }
        if (command == "ai") {
            app::AppEngine engine; std::string problem; auto manifest=engine.find("OrbitAI",&problem);
            if(!manifest) errors << "error: ORBIT AI app not found: " << problem << "\nCreate/check apps/OrbitAI first.\n";
            else { auto validation=engine.validate(*manifest); if(!validation.ok) errors << "error: " << validation.message << '\n'; else processAppCommand(*manifest,output,errors); }
            continue;
        }
        if (command == "app") {
            std::string action, id;
            args >> action;
            args >> std::quoted(id);
            app::AppEngine engine;
            if (action == "create") {
                if (id.empty()) errors << "usage: app create <id>\n";
                else {
                    const auto result = engine.create(id);
                    (result.ok ? output : errors) << (result.ok ? "OK: " : "error: ") << result.message << '\n';
                }
            } else if (action == "list") {
                std::string problem;
                const auto apps = engine.discover(&problem);
                output << "Applications in " << engine.applicationsDirectory().string() << ":\n";
                if (apps.empty()) output << "  (none found)\n";
                for (const auto& item : apps)
                    output << "  " << item.directory.filename().string() << "  " << item.name
                           << "  v" << item.version << "  [" << item.entry << "]\n";
                if (!problem.empty()) errors << "warning: " << problem << '\n';
            } else if (action == "info" || action == "validate" || action == "run") {
                if (id.empty()) { errors << "usage: app " << action << " <id>\n"; continue; }
                std::string problem;
                const auto manifest = engine.find(id, &problem);
                if (!manifest) { errors << "error: " << problem << '\n'; continue; }
                const auto validation = engine.validate(*manifest);
                if (action == "info") {
                    output << "Name: " << manifest->name << "\nVersion: " << manifest->version
                           << "\nEntry: " << manifest->entry << "\nDirectory: "
                           << manifest->directory.string() << "\n";
                    if (!validation.ok) errors << "warning: " << validation.message << '\n';
                } else if (action == "validate") {
                    (validation.ok ? output : errors) << (validation.ok ? "OK: " : "error: ")
                                                      << validation.message << '\n';
                } else if (!validation.ok) {
                    errors << "error: " << validation.message << '\n';
                } else {
                    processAppCommand(*manifest, output, errors);
                }
            } else {
                errors << "usage: app create|list|info|validate|run [id]\n";
            }
            continue;
        }
        if (command == "eval") {
            std::string expression;
            std::getline(args, expression);
            const auto first = expression.find_first_not_of(" \t");
            if (first == std::string::npos) { errors << "usage: eval <expression>\n"; continue; }
            expression.erase(0, first);
            const std::string source = "fn main() -> int { print(" + expression + "); return 0; }";
            executeSource(source, "<repl>", output, errors, true);
            continue;
        }
        errors << "unknown command: " << command << " (type 'help')\n";
    }
    output << "Leaving ORBIT TERMINAL.\n";
    return 0;
}
} // namespace orbit::terminal
