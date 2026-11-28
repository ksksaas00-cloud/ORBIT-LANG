#include "orbit/ir/analysis.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <sstream>
#include <variant>

namespace orbit::ir {
namespace {

bool terminator(Opcode op) {
    return op == Opcode::Branch || op == Opcode::ConditionalBranch || op == Opcode::Return;
}

void replaceOperand(Operand& operand, const std::unordered_map<ValueId, Operand>& replacements) {
    auto* ref = std::get_if<ValueRef>(&operand);
    if (!ref) return;
    auto found = replacements.find(ref->id);
    if (found == replacements.end()) return;
    operand = found->second;
}

std::optional<Type> scalarTypeFromPointer(const Type& pointer) {
    if (pointer.kind != TypeKind::Pointer) return std::nullopt;
    if (pointer.name == "i64") return Type::i64Type();
    if (pointer.name == "f64") return Type::f64Type();
    if (pointer.name == "bool") return Type::boolType();
    if (pointer.name == "string") return Type::stringType();
    return std::nullopt;
}

std::optional<Type> valueType(const Operand& operand,
                              const std::unordered_map<ValueId, Type>& types) {
    if (const auto* c = std::get_if<Constant>(&operand)) return c->type;
    if (const auto* r = std::get_if<ValueRef>(&operand)) {
        auto it = types.find(r->id);
        if (it != types.end()) return it->second;
    }
    return std::nullopt;
}

struct SlotUse {
    ValueId id{};
    Type type;
    std::vector<BlockId> definitionBlocks;
    std::unordered_map<BlockId, ValueId> phiByBlock;
};

} // namespace

bool analyzeControlFlow(const Function& function, ControlFlowAnalysis& result,
                        std::vector<std::string>& errors) {
    result = {};
    if (function.blocks.empty()) {
        errors.push_back("function '" + function.name + "' has no basic blocks");
        return false;
    }

    std::unordered_map<BlockId, const BasicBlock*> blocks;
    for (const auto& block : function.blocks) {
        if (!blocks.emplace(block.id, &block).second) {
            errors.push_back("function '" + function.name + "' has duplicate block ids");
            return false;
        }
    }
    result.entry = function.blocks.front().id;
    for (const auto& block : function.blocks) {
        if (block.instructions.empty()) continue;
        const auto& last = block.instructions.back();
        if (!terminator(last.opcode)) continue;
        for (BlockId target : last.targets) {
            if (!blocks.contains(target)) continue;
            result.successors[block.id].push_back(target);
            result.predecessors[target].push_back(block.id);
        }
    }
    for (auto& [_, list] : result.predecessors) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }
    for (auto& [_, list] : result.successors) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }

    std::queue<BlockId> pending;
    result.reachable.insert(result.entry);
    pending.push(result.entry);
    while (!pending.empty()) {
        const BlockId current = pending.front(); pending.pop();
        for (BlockId next : result.successors[current])
            if (result.reachable.insert(next).second) pending.push(next);
    }

    for (BlockId id : result.reachable) {
        if (id == result.entry) result.dominators[id] = {id};
        else result.dominators[id] = result.reachable;
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (BlockId id : result.reachable) {
            if (id == result.entry) continue;
            std::unordered_set<BlockId> next;
            bool first = true;
            for (BlockId pred : result.predecessors[id]) {
                if (!result.reachable.contains(pred)) continue;
                if (first) { next = result.dominators[pred]; first = false; }
                else {
                    for (auto it = next.begin(); it != next.end();) {
                        if (!result.dominators[pred].contains(*it)) it = next.erase(it);
                        else ++it;
                    }
                }
            }
            if (first) next.clear();
            next.insert(id);
            if (next != result.dominators[id]) {
                result.dominators[id] = std::move(next);
                changed = true;
            }
        }
    }

    for (BlockId id : result.reachable) {
        if (id == result.entry) continue;
        std::optional<BlockId> best;
        std::size_t depth = 0;
        for (BlockId candidate : result.dominators[id]) {
            if (candidate == id) continue;
            const auto d = result.dominators[candidate].size();
            if (!best || d > depth) { best = candidate; depth = d; }
        }
        if (best) {
            result.immediateDominator[id] = *best;
            result.dominatorChildren[*best].push_back(id);
        }
    }
    for (auto& [_, children] : result.dominatorChildren) std::sort(children.begin(), children.end());

    // Cytron's runner algorithm for dominance frontiers.
    for (BlockId block : result.reachable) {
        std::vector<BlockId> preds;
        for (BlockId pred : result.predecessors[block])
            if (result.reachable.contains(pred)) preds.push_back(pred);
        if (preds.size() < 2) continue;
        const auto idomIt = result.immediateDominator.find(block);
        const std::optional<BlockId> stop = idomIt == result.immediateDominator.end()
            ? std::nullopt : std::optional<BlockId>{idomIt->second};
        for (BlockId pred : preds) {
            BlockId runner = pred;
            std::unordered_set<BlockId> visited;
            while ((!stop || runner != *stop) && visited.insert(runner).second) {
                result.dominanceFrontier[runner].insert(block);
                auto parent = result.immediateDominator.find(runner);
                if (parent == result.immediateDominator.end()) break;
                runner = parent->second;
            }
        }
    }
    return true;
}

bool promoteAllocasToSSA(Module& module, SSAReport& report) {
    report = {};
    std::vector<VerificationError> verification;
    if (!verify(module, verification)) {
        report.errors.push_back("input module failed IR verification; SSA promotion was not run");
        for (const auto& error : verification)
            report.errors.push_back(error.function + ": " + error.message);
        return false;
    }

    for (auto& function : module.functions) {
        if (function.blocks.empty()) continue;
        Function candidate = function;
        ControlFlowAnalysis cfg;
        std::vector<std::string> cfgErrors;
        if (!analyzeControlFlow(candidate, cfg, cfgErrors)) {
            report.errors.insert(report.errors.end(), cfgErrors.begin(), cfgErrors.end());
            return false;
        }

        std::unordered_map<ValueId, Type> types;
        ValueId nextId = 0;
        for (const auto& parameter : candidate.parameters) {
            types[parameter.id] = parameter.type;
            if (parameter.id >= nextId && parameter.id != std::numeric_limits<ValueId>::max()) nextId = parameter.id + 1;
        }
        for (const auto& block : candidate.blocks) for (const auto& inst : block.instructions) if (inst.result) {
            types[inst.result->id] = inst.result->type;
            if (inst.result->id >= nextId && inst.result->id != std::numeric_limits<ValueId>::max()) nextId = inst.result->id + 1;
        }

        std::map<ValueId, SlotUse> slots;
        const BlockId entry = candidate.blocks.front().id;
        for (const auto& inst : candidate.blocks.front().instructions) {
            if (inst.opcode == Opcode::Alloca && inst.result) {
                auto type = scalarTypeFromPointer(inst.result->type);
                if (type) slots.emplace(inst.result->id, SlotUse{inst.result->id, *type, {}, {}});
            }
        }
        if (slots.empty()) continue;

        std::unordered_set<ValueId> escaped;
        for (const auto& block : candidate.blocks) for (const auto& inst : block.instructions) {
            for (std::size_t i = 0; i < inst.operands.size(); ++i) {
                const auto* ref = std::get_if<ValueRef>(&inst.operands[i]);
                if (!ref || !slots.contains(ref->id)) continue;
                const bool validLoad = inst.opcode == Opcode::Load && i == 0 && inst.operands.size() == 1 && inst.result && inst.result->type == slots.at(ref->id).type;
                const bool validStore = inst.opcode == Opcode::Store && i == 0 && inst.operands.size() == 2 && valueType(inst.operands[1], types) == std::optional<Type>{slots.at(ref->id).type};
                if (!validLoad && !validStore) escaped.insert(ref->id);
            }
            for (const auto& incoming : inst.incoming) {
                if (const auto* ref = std::get_if<ValueRef>(&incoming.value); ref && slots.contains(ref->id)) escaped.insert(ref->id);
            }
        }
        for (ValueId id : escaped) slots.erase(id);
        if (slots.empty()) continue;

        std::unordered_map<ValueId, std::vector<std::pair<BlockId, std::size_t>>> loads;
        std::unordered_map<ValueId, std::vector<std::pair<BlockId, std::size_t>>> stores;
        for (const auto& block : candidate.blocks) {
            for (std::size_t i = 0; i < block.instructions.size(); ++i) {
                const auto& inst = block.instructions[i];
                if ((inst.opcode != Opcode::Load && inst.opcode != Opcode::Store) || inst.operands.empty()) continue;
                const auto* ptr = std::get_if<ValueRef>(&inst.operands[0]);
                if (!ptr || !slots.contains(ptr->id)) continue;
                if (inst.opcode == Opcode::Load) loads[ptr->id].push_back({block.id, i});
                else {
                    stores[ptr->id].push_back({block.id, i});
                    slots[ptr->id].definitionBlocks.push_back(block.id);
                }
            }
        }

        bool failed = false;
        std::unordered_map<ValueId, std::unordered_map<BlockId, ValueId>> phiIds;
        for (auto& [slotId, slot] : slots) {
            // Compute per-slot live-in blocks so PHIs are only placed where the
            // incoming value can actually be observed before a local store.
            std::unordered_map<BlockId, bool> useBeforeDef, hasDefinition, liveIn, liveOut;
            for (const auto& block : candidate.blocks) {
                bool defined = false;
                for (const auto& inst : block.instructions) {
                    if ((inst.opcode != Opcode::Load && inst.opcode != Opcode::Store) || inst.operands.empty()) continue;
                    const auto* ptr = std::get_if<ValueRef>(&inst.operands[0]);
                    if (!ptr || ptr->id != slotId) continue;
                    if (inst.opcode == Opcode::Load && !defined) useBeforeDef[block.id] = true;
                    if (inst.opcode == Opcode::Store) defined = true;
                }
                hasDefinition[block.id] = defined;
            }
            bool livenessChanged = true;
            while (livenessChanged) {
                livenessChanged = false;
                for (auto it = candidate.blocks.rbegin(); it != candidate.blocks.rend(); ++it) {
                    const BlockId id = it->id;
                    bool out = false;
                    for (BlockId successor : cfg.successors[id]) out = out || liveIn[successor];
                    const bool in = useBeforeDef[id] || (out && !hasDefinition[id]);
                    if (out != liveOut[id] || in != liveIn[id]) {
                        liveOut[id] = out; liveIn[id] = in; livenessChanged = true;
                    }
                }
            }

            std::queue<BlockId> work;
            std::unordered_set<BlockId> queued;
            for (BlockId def : slot.definitionBlocks) if (queued.insert(def).second) work.push(def);
            std::unordered_set<BlockId> placed;
            while (!work.empty()) {
                BlockId block = work.front(); work.pop();
                for (BlockId frontier : cfg.dominanceFrontier[block]) {
                    if (!cfg.reachable.contains(frontier) || !liveIn[frontier] || !placed.insert(frontier).second) continue;
                    if (nextId == std::numeric_limits<ValueId>::max()) { failed = true; break; }
                    const ValueId phiId = nextId++;
                    phiIds[slotId][frontier] = phiId;
                    slot.phiByBlock[frontier] = phiId;
                    if (std::find(slot.definitionBlocks.begin(), slot.definitionBlocks.end(), frontier) == slot.definitionBlocks.end() && queued.insert(frontier).second)
                        work.push(frontier);
                }
                if (failed) break;
            }
            if (failed) break;
        }
        if (failed) { report.errors.push_back("value id space exhausted during PHI insertion in '" + candidate.name + "'"); return false; }

        for (const auto& [slotId, slot] : slots) {
            for (const auto& [blockId, phiId] : slot.phiByBlock) {
                auto blockIt = std::find_if(candidate.blocks.begin(), candidate.blocks.end(), [&](const BasicBlock& b) { return b.id == blockId; });
                if (blockIt == candidate.blocks.end()) continue;
                Instruction phi;
                phi.opcode = Opcode::Phi;
                phi.result = Value{phiId, slot.type, "ssa_" + std::to_string(slotId)};
                auto pos = std::find_if(blockIt->instructions.begin(), blockIt->instructions.end(), [](const Instruction& i) { return i.opcode != Opcode::Phi; });
                blockIt->instructions.insert(pos, std::move(phi));
                ++report.phiNodesInserted;
                types[phiId] = slot.type;
            }
        }

        std::unordered_map<ValueId, Operand> replacements;
        std::unordered_map<ValueId, std::vector<Operand>> stacks;
        for (const auto& [id, _] : slots) stacks[id] = {};
        std::unordered_map<BlockId, std::vector<Instruction>> rewritten;
        std::function<void(BlockId)> rename = [&](BlockId blockId) {
            if (failed) return;
            auto blockIt = std::find_if(candidate.blocks.begin(), candidate.blocks.end(), [&](const BasicBlock& b) { return b.id == blockId; });
            if (blockIt == candidate.blocks.end()) return;
            std::unordered_map<ValueId, std::size_t> oldSizes;
            for (const auto& [id, stack] : stacks) oldSizes[id] = stack.size();
            std::vector<Instruction> output;
            output.reserve(blockIt->instructions.size());

            for (auto inst : blockIt->instructions) {
                if (inst.opcode == Opcode::Phi && inst.result) {
                    for (auto& incoming : inst.incoming) replaceOperand(incoming.value, replacements);
                    for (auto& [slotId, slot] : slots) {
                        if (slot.phiByBlock.contains(blockId) && slot.phiByBlock.at(blockId) == inst.result->id)
                            stacks[slotId].push_back(ValueRef{inst.result->id});
                    }
                    output.push_back(std::move(inst));
                    continue;
                }
                for (auto& operand : inst.operands) replaceOperand(operand, replacements);
                if (inst.opcode == Opcode::Alloca && inst.result && slots.contains(inst.result->id)) continue;

                ValueId slotId = 0;
                bool isSlotOperation = false;
                if (!inst.operands.empty()) {
                    if (const auto* ref = std::get_if<ValueRef>(&inst.operands[0]); ref && slots.contains(ref->id)) {
                        slotId = ref->id;
                        isSlotOperation = true;
                    }
                }
                if (isSlotOperation && inst.opcode == Opcode::Load) {
                    auto& stack = stacks[slotId];
                    if (stack.empty()) { failed = true; report.errors.push_back("uninitialized variable reaches a load during SSA promotion in function '" + candidate.name + "'"); break; }
                    if (inst.result) replacements[inst.result->id] = stack.back();
                    ++report.loadsRemoved;
                    continue;
                }
                if (isSlotOperation && inst.opcode == Opcode::Store) {
                    Operand stored = inst.operands[1];
                    replaceOperand(stored, replacements);
                    stacks[slotId].push_back(std::move(stored));
                    ++report.storesRemoved;
                    continue;
                }
                if (inst.opcode == Opcode::Phi) {
                    for (auto& incoming : inst.incoming) replaceOperand(incoming.value, replacements);
                }
                output.push_back(std::move(inst));
            }
            if (failed) return;

            for (BlockId successor : cfg.successors[blockId]) {
                auto succIt = std::find_if(candidate.blocks.begin(), candidate.blocks.end(), [&](const BasicBlock& b) { return b.id == successor; });
                if (succIt == candidate.blocks.end()) continue;
                for (auto& [slotId, slot] : slots) {
                    auto phi = slot.phiByBlock.find(successor);
                    if (phi == slot.phiByBlock.end()) continue;
                    auto stack = stacks[slotId];
                    if (stack.empty()) { failed = true; report.errors.push_back("variable is not initialized on every incoming edge during SSA promotion in function '" + candidate.name + "'"); return; }
                    auto rewrittenSuccessor = rewritten.find(successor);
                    if (rewrittenSuccessor != rewritten.end()) {
                        auto phiInst = std::find_if(rewrittenSuccessor->second.begin(), rewrittenSuccessor->second.end(), [&](const Instruction& i) { return i.result && i.result->id == phi->second; });
                        if (phiInst != rewrittenSuccessor->second.end()) phiInst->incoming.push_back(PhiIncoming{blockId, stack.back()});
                    } else {
                        auto phiInst = std::find_if(succIt->instructions.begin(), succIt->instructions.end(), [&](const Instruction& i) { return i.result && i.result->id == phi->second; });
                        if (phiInst != succIt->instructions.end()) phiInst->incoming.push_back(PhiIncoming{blockId, stack.back()});
                    }
                }
            }
            rewritten[blockId] = std::move(output);
            for (BlockId child : cfg.dominatorChildren[blockId]) rename(child);
            for (auto& [id, stack] : stacks) stack.resize(oldSizes[id]);
        };

        rename(entry);
        if (failed) return false;
        for (auto& block : candidate.blocks) {
            auto it = rewritten.find(block.id);
            if (it != rewritten.end()) block.instructions = std::move(it->second);
        }
        // Unreachable blocks are intentionally untouched; reachable SSA values are handled by the tree walk.
        std::vector<VerificationError> after;
        Module checkModule = module;
        auto checkFunction = std::find_if(checkModule.functions.begin(), checkModule.functions.end(),
            [&](const Function& item) { return item.name == candidate.name; });
        if (checkFunction != checkModule.functions.end()) *checkFunction = candidate;
        if (!verify(checkModule, after)) {
            report.errors.push_back("SSA promotion produced invalid IR in function '" + candidate.name + "'");
            for (const auto& error : after) report.errors.push_back(error.message);
            return false;
        }
        report.allocasPromoted += slots.size();
        function = std::move(candidate);
    }

    std::vector<VerificationError> finalErrors;
    if (!verify(module, finalErrors)) {
        report.errors.push_back("module verification failed after SSA promotion");
        for (const auto& error : finalErrors) report.errors.push_back(error.function + ": " + error.message);
        return false;
    }
    return true;
}

} // namespace orbit::ir
