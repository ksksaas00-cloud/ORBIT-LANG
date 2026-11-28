#include "orbit/ir/analysis.hpp"
#include "orbit/ast.hpp"
#include "orbit/diagnostic.hpp"
#include "orbit/ir/lowering.hpp"
#include "orbit/lexer.hpp"
#include "orbit/parser.hpp"
#include "orbit/semantic.hpp"

#include <cassert>
#include <cstdint>
#include <vector>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

using namespace orbit::ir;

#ifndef ORBIT_SOURCE_DIR
#define ORBIT_SOURCE_DIR "."
#endif

static Instruction value(Opcode op, ValueId result, Type type, std::vector<Operand> operands = {}) {
    Instruction i; i.opcode = op; i.result = Value{result, std::move(type), {}}; i.operands = std::move(operands); return i;
}
static Instruction effect(Opcode op, std::vector<Operand> operands = {}, std::vector<BlockId> targets = {}) {
    Instruction i; i.opcode = op; i.operands = std::move(operands); i.targets = std::move(targets); return i;
}

int main() {
    // Diamond CFG: verify the dominator tree/frontier and insert a merge PHI.
    Module diamond; diamond.name = "ssa_diamond";
    Function f; f.name = "main"; f.returnType = Type::i64Type();
    f.parameters.push_back(Value{0, Type::boolType(), "condition"});
    BasicBlock entry{0, "entry", {}};
    entry.instructions.push_back(value(Opcode::Alloca, 1, Type::named(TypeKind::Pointer, "i64")));
    entry.instructions.push_back(value(Opcode::Constant, 2, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{10}}}));
    entry.instructions.push_back(effect(Opcode::Store, {ValueRef{1}, ValueRef{2}}));
    entry.instructions.push_back(effect(Opcode::ConditionalBranch, {ValueRef{0}}, {1, 2}));
    BasicBlock left{1, "left", {}};
    left.instructions.push_back(value(Opcode::Constant, 3, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{20}}}));
    left.instructions.push_back(effect(Opcode::Store, {ValueRef{1}, ValueRef{3}}));
    left.instructions.push_back(effect(Opcode::Branch, {}, {3}));
    BasicBlock right{2, "right", {}};
    right.instructions.push_back(value(Opcode::Constant, 4, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{30}}}));
    right.instructions.push_back(effect(Opcode::Store, {ValueRef{1}, ValueRef{4}}));
    right.instructions.push_back(effect(Opcode::Branch, {}, {3}));
    BasicBlock merge{3, "merge", {}};
    merge.instructions.push_back(value(Opcode::Load, 5, Type::i64Type(), {ValueRef{1}}));
    merge.instructions.push_back(effect(Opcode::Return, {ValueRef{5}}));
    f.blocks = {entry, left, right, merge}; diamond.functions.push_back(f);

    std::vector<VerificationError> verifyErrors;
    assert(verify(diamond, verifyErrors));
    ControlFlowAnalysis cfg; std::vector<std::string> cfgErrors;
    assert(analyzeControlFlow(diamond.functions.front(), cfg, cfgErrors));
    assert(cfg.immediateDominator.at(3) == 0);
    assert(cfg.dominanceFrontier.at(1).contains(3));
    assert(cfg.dominanceFrontier.at(2).contains(3));

    SSAReport report;
    assert(promoteAllocasToSSA(diamond, report));
    assert(report.allocasPromoted == 1);
    assert(report.loadsRemoved == 1 && report.storesRemoved == 3);
    assert(report.phiNodesInserted == 1);
    assert(verify(diamond, verifyErrors));
    bool sawPhi = false, sawMemory = false;
    for (const auto& block : diamond.functions.front().blocks) for (const auto& inst : block.instructions) {
        sawPhi |= inst.opcode == Opcode::Phi;
        sawMemory |= inst.opcode == Opcode::Alloca || inst.opcode == Opcode::Load || inst.opcode == Opcode::Store;
    }
    assert(sawPhi && !sawMemory);
    const auto& phi = diamond.functions.front().blocks.back().instructions.front();
    assert(phi.opcode == Opcode::Phi && phi.incoming.size() == 2);

    // Loop-carried value: the header PHI receives the entry value and back-edge update.
    Module loop; loop.name = "ssa_loop";
    Function lf; lf.name = "loop"; lf.returnType = Type::i64Type();
    BasicBlock le{0, "entry", {}};
    le.instructions.push_back(value(Opcode::Alloca, 0, Type::named(TypeKind::Pointer, "i64")));
    le.instructions.push_back(value(Opcode::Constant, 1, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{0}}}));
    le.instructions.push_back(effect(Opcode::Store, {ValueRef{0}, ValueRef{1}}));
    le.instructions.push_back(effect(Opcode::Branch, {}, {1}));
    BasicBlock header{1, "header", {}};
    header.instructions.push_back(value(Opcode::Load, 2, Type::i64Type(), {ValueRef{0}}));
    header.instructions.push_back(value(Opcode::Constant, 3, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{3}}}));
    header.instructions.push_back(value(Opcode::Less, 4, Type::boolType(), {ValueRef{2}, ValueRef{3}}));
    header.instructions.push_back(effect(Opcode::ConditionalBranch, {ValueRef{4}}, {2, 3}));
    BasicBlock body{2, "body", {}};
    body.instructions.push_back(value(Opcode::Load, 5, Type::i64Type(), {ValueRef{0}}));
    body.instructions.push_back(value(Opcode::Constant, 6, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{1}}}));
    body.instructions.push_back(value(Opcode::Add, 7, Type::i64Type(), {ValueRef{5}, ValueRef{6}}));
    body.instructions.push_back(effect(Opcode::Store, {ValueRef{0}, ValueRef{7}}));
    body.instructions.push_back(effect(Opcode::Branch, {}, {1}));
    BasicBlock exit{3, "exit", {}};
    exit.instructions.push_back(value(Opcode::Load, 8, Type::i64Type(), {ValueRef{0}}));
    exit.instructions.push_back(effect(Opcode::Return, {ValueRef{8}}));
    lf.blocks = {le, header, body, exit}; loop.functions.push_back(lf);
    assert(verify(loop, verifyErrors));
    SSAReport loopReport;
    if (!promoteAllocasToSSA(loop, loopReport)) { for (const auto& e : loopReport.errors) std::cerr << e << "\n"; return 2; }
    assert(loopReport.phiNodesInserted == 1);
    assert(verify(loop, verifyErrors));
    const auto& headerPhi = loop.functions.front().blocks[1].instructions.front();
    assert(headerPhi.opcode == Opcode::Phi && headerPhi.incoming.size() == 2);

    // End-to-end frontend -> IR lowering -> SSA promotion on a real ORBIT source file.
    std::ifstream example(std::string(ORBIT_SOURCE_DIR) + "/examples/ssa_diamond_rev2.orb");
    assert(example.good());
    std::ostringstream source; source << example.rdbuf();
    orbit::DiagnosticEngine diagnostics;
    orbit::Lexer lexer(source.str(), diagnostics, "ssa_diamond_rev2.orb");
    auto tokens = lexer.scanTokens();
    orbit::Parser parser(tokens, diagnostics); if (!parser.parse()) { diagnostics.print(std::cerr, "ssa_diamond_rev2.orb"); return 3; }
    orbit::SemanticAnalyzer semantic(tokens, diagnostics);
    if (!semantic.analyze()) { diagnostics.print(std::cerr, "ssa_diamond_rev2.orb"); assert(false); }
    orbit::AstBuilder astBuilder(tokens);
    auto ast = astBuilder.build();
    Module sourceModule;
    orbit::ir::AstToIRLowering lowering(tokens, diagnostics);
    assert(lowering.lower(ast, sourceModule, "ssa_diamond_rev2.orb"));
    SSAReport sourceReport;
    assert(promoteAllocasToSSA(sourceModule, sourceReport));
    assert(sourceReport.allocasPromoted >= 1 && sourceReport.phiNodesInserted >= 1);
    assert(verify(sourceModule, verifyErrors));

    // Do not promote a local whose value is missing on one incoming path.
    Module maybeUninitialized; maybeUninitialized.name = "ssa_uninitialized";
    Function uf; uf.name = "main"; uf.returnType = Type::i64Type();
    uf.parameters.push_back(Value{0, Type::boolType(), "condition"});
    BasicBlock ue{0, "entry", {}};
    ue.instructions.push_back(value(Opcode::Alloca, 1, Type::named(TypeKind::Pointer, "i64")));
    ue.instructions.push_back(effect(Opcode::ConditionalBranch, {ValueRef{0}}, {1, 2}));
    BasicBlock ul{1, "left", {}};
    ul.instructions.push_back(value(Opcode::Constant, 2, Type::i64Type(), {Constant{Type::i64Type(), std::int64_t{5}}}));
    ul.instructions.push_back(effect(Opcode::Store, {ValueRef{1}, ValueRef{2}}));
    ul.instructions.push_back(effect(Opcode::Branch, {}, {3}));
    BasicBlock ur{2, "right", {}}; ur.instructions.push_back(effect(Opcode::Branch, {}, {3}));
    BasicBlock um{3, "merge", {}};
    um.instructions.push_back(value(Opcode::Load, 3, Type::i64Type(), {ValueRef{1}}));
    um.instructions.push_back(effect(Opcode::Return, {ValueRef{3}}));
    uf.blocks = {ue, ul, ur, um}; maybeUninitialized.functions.push_back(uf);
    assert(verify(maybeUninitialized, verifyErrors));
    SSAReport unsafeReport;
    assert(!promoteAllocasToSSA(maybeUninitialized, unsafeReport));
    assert(!unsafeReport.errors.empty());
    bool originalAllocaRemains = false;
    for (const auto& block : maybeUninitialized.functions.front().blocks)
        for (const auto& inst : block.instructions) originalAllocaRemains |= inst.opcode == Opcode::Alloca;
    assert(originalAllocaRemains);

    return 0;
}
