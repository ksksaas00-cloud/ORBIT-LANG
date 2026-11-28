#pragma once

#include "orbit/ir/ir.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace orbit::ir {

struct ControlFlowAnalysis {
    BlockId entry{0};
    std::unordered_set<BlockId> reachable;
    std::unordered_map<BlockId, std::vector<BlockId>> predecessors;
    std::unordered_map<BlockId, std::vector<BlockId>> successors;
    std::unordered_map<BlockId, std::unordered_set<BlockId>> dominators;
    std::unordered_map<BlockId, BlockId> immediateDominator;
    std::unordered_map<BlockId, std::vector<BlockId>> dominatorChildren;
    std::unordered_map<BlockId, std::unordered_set<BlockId>> dominanceFrontier;
};

struct SSAReport {
    std::size_t allocasPromoted{0};
    std::size_t loadsRemoved{0};
    std::size_t storesRemoved{0};
    std::size_t phiNodesInserted{0};
    std::vector<std::string> errors;
};

// Computes CFG reachability, dominators, the dominator tree and dominance frontiers.
bool analyzeControlFlow(const Function& function, ControlFlowAnalysis& result,
                        std::vector<std::string>& errors);

// Promotes safe scalar entry-block allocas to SSA values and inserts PHI nodes.
// Unsupported or escaping allocas are conservatively left untouched.
bool promoteAllocasToSSA(Module& module, SSAReport& report);

} // namespace orbit::ir
