#include "orbit/backend/machine_ir.hpp"
#include <algorithm>
#include <map>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
namespace orbit::backend {
namespace {
bool supportedType(const ir::Type& t, const TargetDescription& target) {
    return t.kind == ir::TypeKind::Bool || t.kind == ir::TypeKind::I64 || t.kind == ir::TypeKind::F64 ||
           (t.kind == ir::TypeKind::Pointer && scalarTypeLayout(t, target).has_value());
}
std::optional<MachineOpcode> translate(ir::Opcode op) {
    using I=ir::Opcode; using M=MachineOpcode;
    switch(op) {
    case I::Constant:return M::LoadImmediate; case I::Add:return M::Add; case I::Subtract:return M::Subtract; case I::Multiply:return M::Multiply;
    case I::Divide:return M::Divide; case I::Modulo:return M::Modulo; case I::Not:return M::Not;
    case I::Equal:return M::Equal; case I::NotEqual:return M::NotEqual; case I::Less:return M::Less;
    case I::LessEqual:return M::LessEqual; case I::Greater:return M::Greater; case I::GreaterEqual:return M::GreaterEqual;
    case I::Call:return M::Call; case I::ExternalCall:return M::ExternalCall; case I::Branch:return M::Branch; case I::ConditionalBranch:return M::ConditionalBranch; case I::Return:return M::Return;
    default:return std::nullopt;
    }
}
struct Copy { VirtualRegister dst; MachineOperand src; ir::Type type; };
void parallelCopies(MachineBasicBlock& block, std::vector<Copy> pending, VirtualRegister& next, std::vector<ir::Type>& registerTypes, std::size_t& count) {
    pending.erase(std::remove_if(pending.begin(),pending.end(),[](const Copy& c){auto*r=std::get_if<VirtualRegister>(&c.src);return r&&*r==c.dst;}),pending.end());
    while(!pending.empty()) {
        std::optional<std::size_t> ready;
        for(std::size_t i=0;i<pending.size();++i) {
            bool used=false;
            for(const auto& c:pending) if(auto*r=std::get_if<VirtualRegister>(&c.src);r&&*r==pending[i].dst){used=true;break;}
            if(!used){ready=i;break;}
        }
        if(ready){auto c=pending[*ready];block.instructions.push_back({MachineOpcode::Copy,c.dst,c.type,{c.src},{},{}});++count;pending.erase(pending.begin()+static_cast<std::ptrdiff_t>(*ready));continue;}
        const auto preserved=pending.front().dst;const auto type=pending.front().type;const auto temp=next++;registerTypes.push_back(type);
        block.instructions.push_back({MachineOpcode::Copy,temp,type,{MachineOperand{preserved}},{},{}});++count;
        for(auto& c:pending)if(auto*r=std::get_if<VirtualRegister>(&c.src);r&&*r==preserved)c.src=temp;
    }
}
std::vector<VirtualRegister> uses(const MachineInstruction& ins){std::vector<VirtualRegister> out;for(const auto&o:ins.operands)if(auto*r=std::get_if<VirtualRegister>(&o))out.push_back(*r);return out;}
}
bool verifyMachineIR(const MachineModule& module, std::vector<std::string>& errors) {
    errors.clear();
    if (module.functions.empty()) errors.push_back("machine module contains no functions");
    std::unordered_map<std::string,const MachineFunction*> functionsByName;for(const auto& fn:module.functions)if(!functionsByName.emplace(fn.name,&fn).second)errors.push_back("machine module contains duplicate function names");
    std::unordered_map<std::string,const ir::ExternalFunctionDefinition*> externalsByName;for(const auto& ext:module.externalFunctions)if(!externalsByName.emplace(ext.name,&ext).second)errors.push_back("machine module contains duplicate external function declarations");
    for (const auto& function : module.functions) {
        const auto fail = [&](const std::string& message) {
            errors.push_back("function '" + function.name + "': " + message);
        };
        if (function.blocks.empty()) { fail("has no basic blocks"); continue; }
        std::unordered_map<MachineBlockId, const MachineBasicBlock*> blocks;
        for (const auto& block : function.blocks)
            if (!blocks.emplace(block.id, &block).second) fail("contains duplicate machine block ids");
        for (auto parameter : function.parameters)
            if (parameter >= function.virtualRegisterTypes.size()) fail("parameter references an unknown virtual register");

        auto operandType = [&](const MachineOperand& operand) -> std::optional<ir::Type> {
            if (const auto* reg = std::get_if<VirtualRegister>(&operand)) {
                if (*reg >= function.virtualRegisterTypes.size()) return std::nullopt;
                return function.virtualRegisterTypes[*reg];
            }
            const auto& value = std::get<MachineImmediate>(operand).value;
            if (std::holds_alternative<std::int64_t>(value)) return ir::Type::i64Type();
            if (std::holds_alternative<double>(value)) return ir::Type::f64Type();
            return ir::Type::boolType();
        };

        for (const auto& block : function.blocks) {
            if (block.instructions.empty()) { fail("block '" + block.name + "' is empty and has no terminator"); continue; }
            for (std::size_t index = 0; index < block.instructions.size(); ++index) {
                const auto& instruction = block.instructions[index];
                const bool terminator = instruction.opcode == MachineOpcode::Branch ||
                    instruction.opcode == MachineOpcode::ConditionalBranch || instruction.opcode == MachineOpcode::Return;
                if (terminator && index + 1 != block.instructions.size())
                    fail("block '" + block.name + "' has an instruction after a terminator");
                if (instruction.result) {
                    if (*instruction.result >= function.virtualRegisterTypes.size()) fail("instruction defines an unknown virtual register");
                    else if (!(function.virtualRegisterTypes[*instruction.result] == instruction.resultType))
                        fail("instruction result type disagrees with virtual-register type table");
                }
                std::vector<std::optional<ir::Type>> operandTypes;
                for (const auto& operand : instruction.operands) {
                    auto type = operandType(operand);
                    if (!type) fail("instruction uses an unknown virtual register");
                    operandTypes.push_back(type);
                }
                for (auto target : instruction.targets)
                    if (!blocks.contains(target)) fail("branch references an unknown basic block");

                const auto require = [&](std::size_t count) {
                    if (instruction.operands.size() != count) fail("instruction '" + std::string(machineOpcodeName(instruction.opcode)) + "' has invalid operand count");
                };
                switch (instruction.opcode) {
                case MachineOpcode::Copy:
                    require(1);
                    if (!instruction.result) fail("copy has no destination");
                    else if (operandTypes.size() == 1 && operandTypes[0] && !(*operandTypes[0] == instruction.resultType)) fail("copy source and destination types differ");
                    if (!instruction.targets.empty()) fail("copy cannot have branch targets");
                    break;
                case MachineOpcode::LoadImmediate:
                    require(1);
                    if (!instruction.result) fail("constant has no destination");
                    if (instruction.operands.size() == 1 && !std::holds_alternative<MachineImmediate>(instruction.operands[0])) fail("constant operand must be immediate");
                    if (operandTypes.size() == 1 && operandTypes[0] && !(*operandTypes[0] == instruction.resultType)) fail("constant type differs from destination type");
                    break;
                case MachineOpcode::Add: case MachineOpcode::Subtract: case MachineOpcode::Multiply:
                case MachineOpcode::Divide: case MachineOpcode::Modulo:
                    require(2);
                    if (!instruction.result || (instruction.resultType.kind != ir::TypeKind::I64 && instruction.resultType.kind != ir::TypeKind::F64)) fail("arithmetic result must be numeric");
                    if (operandTypes.size() == 2 && operandTypes[0] && operandTypes[1] &&
                        (!(*operandTypes[0] == *operandTypes[1]) || !(*operandTypes[0] == instruction.resultType))) fail("arithmetic operand types must match the result type");
                    break;
                case MachineOpcode::Not:
                    require(1);
                    if (!instruction.result || instruction.resultType.kind != ir::TypeKind::Bool) fail("logical not result must be bool");
                    if (operandTypes.size() == 1 && operandTypes[0] && operandTypes[0]->kind != ir::TypeKind::Bool) fail("logical not operand must be bool");
                    break;
                case MachineOpcode::Equal: case MachineOpcode::NotEqual: case MachineOpcode::Less:
                case MachineOpcode::LessEqual: case MachineOpcode::Greater: case MachineOpcode::GreaterEqual:
                    require(2);
                    if (!instruction.result || instruction.resultType.kind != ir::TypeKind::Bool) fail("comparison result must be bool");
                    if (operandTypes.size() == 2 && operandTypes[0] && operandTypes[1] && !(*operandTypes[0] == *operandTypes[1])) fail("comparison operands must have matching types");
                    break;
                case MachineOpcode::Branch:
                    require(0);
                    if (instruction.targets.size() != 1) fail("branch requires one target");
                    break;
                case MachineOpcode::ConditionalBranch:
                    require(1);
                    if (instruction.targets.size() != 2) fail("conditional branch requires two targets");
                    if (operandTypes.size() == 1 && operandTypes[0] && operandTypes[0]->kind != ir::TypeKind::Bool) fail("conditional branch condition must be bool");
                    break;
                case MachineOpcode::Call: {
                    if (!instruction.targets.empty()) fail("call cannot have branch targets");
                    const auto callee=functionsByName.find(instruction.symbol);
                    if(callee==functionsByName.end()){fail("call references unknown function '"+instruction.symbol+"'");break;}
                    const auto& target=*callee->second;
                    if(instruction.operands.size()!=target.parameters.size())fail("call argument count differs from callee signature");
                    for(std::size_t a=0;a<std::min(instruction.operands.size(),target.parameters.size());++a)if(operandTypes[a]&& !(*operandTypes[a]==target.virtualRegisterTypes[target.parameters[a]]))fail("call argument type differs from callee parameter type");
                    if(target.returnType.kind==ir::TypeKind::Void){if(instruction.result)fail("void call cannot define a result");}
                    else if(!instruction.result||!(instruction.resultType==target.returnType))fail("call result type differs from callee return type");
                    break;
                }
                case MachineOpcode::ExternalCall: {
                    if(!instruction.targets.empty())fail("external call cannot have branch targets");
                    const auto callee=externalsByName.find(instruction.symbol);if(callee==externalsByName.end()){fail("external call references undeclared symbol '"+instruction.symbol+"'");break;}
                    const auto& target=*callee->second;if(target.callingConvention!="c")fail("unsupported external calling convention '"+target.callingConvention+"'");
                    if(instruction.operands.size()!=target.parameters.size())fail("external call argument count differs from declaration");
                    for(std::size_t a=0;a<std::min(instruction.operands.size(),target.parameters.size());++a)if(operandTypes[a]&&!(*operandTypes[a]==target.parameters[a]))fail("external call argument type differs from declaration");
                    if(target.returnType.kind==ir::TypeKind::Void){if(instruction.result)fail("void external call cannot define a result");}else if(!instruction.result||!(instruction.resultType==target.returnType))fail("external call result type differs from declaration");
                    break;
                }
                case MachineOpcode::Return:
                    if (function.returnType.kind == ir::TypeKind::Void) require(0); else require(1);
                    if (function.returnType.kind != ir::TypeKind::Void && operandTypes.size() == 1 && operandTypes[0] && !(*operandTypes[0] == function.returnType)) fail("return operand type differs from function return type");
                    break;
                }
            }
            if (!block.instructions.empty()) {
                const auto op = block.instructions.back().opcode;
                if (op != MachineOpcode::Branch && op != MachineOpcode::ConditionalBranch && op != MachineOpcode::Return)
                    fail("block '" + block.name + "' does not end in a terminator");
            }
        }
    }
    return errors.empty();
}

bool lowerToMachineIR(const ir::Module& input,const TargetDescription& target,MachineModule& output,MachineLoweringReport& report){
    output={};report={};output.name=input.name;output.targetTriple=target.triple;output.externalFunctions=input.externalFunctions;
    std::vector<ir::VerificationError> errors;
    if(!ir::verify(input,errors)){for(const auto&e:errors)report.errors.push_back("IR verification: "+e.function+"/"+e.block+": "+e.message);return false;}
    for(const auto& fn:input.functions){
        if(fn.returnType.kind!=ir::TypeKind::Void&&!supportedType(fn.returnType,target)){report.errors.push_back("function '"+fn.name+"': unsupported return type '"+ir::typeName(fn.returnType)+"'");continue;}
        MachineFunction mf;mf.name=fn.name;mf.returnType=fn.returnType;
        std::unordered_map<ir::ValueId,VirtualRegister> regs;VirtualRegister nextReg=0;
        auto assign=[&](const ir::Value& v){if(!supportedType(v.type,target)){report.errors.push_back("function '"+fn.name+"': unsupported value type '"+ir::typeName(v.type)+"'");return;}if(!regs.contains(v.id)){regs.emplace(v.id,nextReg++);mf.virtualRegisterTypes.push_back(v.type);}};
        for(const auto&p:fn.parameters){assign(p);if(regs.contains(p.id))mf.parameters.push_back(regs.at(p.id));}
        for(const auto&b:fn.blocks)for(const auto&i:b.instructions)if(i.result)assign(*i.result);
        if(!report.errors.empty())continue;
        auto operand=[&](const ir::Operand&o)->std::optional<MachineOperand>{
            if(auto*r=std::get_if<ir::ValueRef>(&o)){auto it=regs.find(r->id);if(it==regs.end())return{};return MachineOperand{it->second};}
            const auto&c=std::get<ir::Constant>(o);
            if(c.type.kind!=ir::TypeKind::Bool&&c.type.kind!=ir::TypeKind::I64&&c.type.kind!=ir::TypeKind::F64)return{};
            return MachineOperand{MachineImmediate{std::visit([](const auto&v)->std::variant<std::int64_t,double,bool>{using T=std::decay_t<decltype(v)>;if constexpr(std::is_same_v<T,std::int64_t>||std::is_same_v<T,double>||std::is_same_v<T,bool>)return v;else return std::int64_t{0};},c.value)}};
        };
        std::unordered_map<ir::BlockId,MachineBlockId> blockIds;MachineBlockId nextBlock=0;
        for(const auto&b:fn.blocks)blockIds.emplace(b.id,nextBlock++);
        for(const auto&b:fn.blocks)mf.blocks.push_back({blockIds.at(b.id),b.name,{}});
        std::map<std::pair<ir::BlockId,ir::BlockId>,std::vector<Copy>> edgeCopies;
        for(const auto&succ:fn.blocks)for(const auto&i:succ.instructions){if(i.opcode!=ir::Opcode::Phi)break;if(!i.result)continue;
            for(const auto&incoming:i.incoming){auto src=operand(incoming.value);if(!src){report.errors.push_back("function '"+fn.name+"': unsupported PHI operand");continue;}edgeCopies[{incoming.predecessor,succ.id}].push_back({regs.at(i.result->id),*src,i.result->type});}
            ++report.phiNodesEliminated;
        }
        if(!report.errors.empty())continue;
        std::map<std::pair<ir::BlockId,ir::BlockId>,MachineBlockId> edgeBlocks;
        for(const auto&[edge,_]:edgeCopies)edgeBlocks.emplace(edge,nextBlock++);
        for(std::size_t bi=0;bi<fn.blocks.size();++bi){const auto&srcBlock=fn.blocks[bi];auto&dstBlock=mf.blocks[bi];
            for(const auto&i:srcBlock.instructions){if(i.opcode==ir::Opcode::Phi)continue;auto op=translate(i.opcode);if(!op){report.errors.push_back("function '"+fn.name+"': opcode '"+ir::opcodeName(i.opcode)+"' is not supported by Machine IR");continue;}
                MachineInstruction mi;mi.opcode=*op;mi.symbol=i.symbol;if(i.result){mi.result=regs.at(i.result->id);mi.resultType=i.result->type;}
                for(const auto&o:i.operands){auto v=operand(o);if(!v){report.errors.push_back("function '"+fn.name+"': unsupported instruction operand");break;}mi.operands.push_back(*v);}
                for(auto targetId:i.targets){auto edge=edgeBlocks.find({srcBlock.id,targetId});mi.targets.push_back(edge==edgeBlocks.end()?blockIds.at(targetId):edge->second);}
                dstBlock.instructions.push_back(std::move(mi));++report.instructionsLowered;
            }
        }
        if(!report.errors.empty())continue;
        std::size_t copies=0;
        for(const auto&[edge,assignments]:edgeCopies){MachineBasicBlock eb{edgeBlocks.at(edge),"phi.edge."+std::to_string(edge.first)+"."+std::to_string(edge.second),{}};parallelCopies(eb,assignments,nextReg,mf.virtualRegisterTypes,copies);eb.instructions.push_back({MachineOpcode::Branch,std::nullopt,ir::Type::voidType(),{},{blockIds.at(edge.second)},{}});mf.blocks.push_back(std::move(eb));++report.edgesSplit;++report.instructionsLowered;}
        report.instructionsLowered+=copies;report.virtualRegisters+=nextReg;computeLiveIntervals(mf);output.functions.push_back(std::move(mf));++report.functionsLowered;
    }
    if(report.errors.empty()){std::vector<std::string> machineErrors;if(!verifyMachineIR(output,machineErrors))for(const auto& error:machineErrors)report.errors.push_back(error);}
    return report.errors.empty()&&!output.functions.empty();
}
void computeLiveIntervals(MachineFunction& fn){
    fn.liveIntervals.clear();std::unordered_map<VirtualRegister,ir::Type> types;std::unordered_map<VirtualRegister,std::size_t> starts,ends;
    auto touch=[&](VirtualRegister r,const ir::Type&t,std::size_t p){types.emplace(r,t);auto [s,si]=starts.emplace(r,p);if(!si)s->second=std::min(s->second,p);auto[e,ei]=ends.emplace(r,p);if(!ei)e->second=std::max(e->second,p);};
    for(auto p:fn.parameters)touch(p,p<fn.virtualRegisterTypes.size()?fn.virtualRegisterTypes[p]:ir::Type::i64Type(),0);
    std::unordered_map<MachineBlockId,std::unordered_set<VirtualRegister>> useSet,defSet,inSet,outSet;std::unordered_map<MachineBlockId,std::size_t> bstart,bend;std::size_t pos=0;
    for(const auto&b:fn.blocks){bstart[b.id]=pos;for(const auto&i:b.instructions){for(auto r:uses(i)){if(!defSet[b.id].contains(r))useSet[b.id].insert(r);touch(r,types.contains(r)?types[r]:(r<fn.virtualRegisterTypes.size()?fn.virtualRegisterTypes[r]:ir::Type::i64Type()),pos);}if(i.result){touch(*i.result,i.resultType,pos);defSet[b.id].insert(*i.result);}++pos;}bend[b.id]=pos?pos-1:0;}
    bool changed=true;while(changed){changed=false;for(auto it=fn.blocks.rbegin();it!=fn.blocks.rend();++it){const auto&b=*it;std::unordered_set<VirtualRegister> out;if(!b.instructions.empty())for(auto succ:b.instructions.back().targets){auto f=inSet.find(succ);if(f!=inSet.end())out.insert(f->second.begin(),f->second.end());}auto in=useSet[b.id];for(auto r:out)if(!defSet[b.id].contains(r))in.insert(r);if(out!=outSet[b.id]||in!=inSet[b.id]){outSet[b.id]=std::move(out);inSet[b.id]=std::move(in);changed=true;}}}
    for(const auto&b:fn.blocks){for(auto r:inSet[b.id]){if(!starts.contains(r))starts[r]=bstart[b.id];else starts[r]=std::min(starts[r],bstart[b.id]);if(!ends.contains(r))ends[r]=bstart[b.id];}for(auto r:outSet[b.id]){if(!starts.contains(r))starts[r]=bstart[b.id];ends[r]=std::max(ends[r],bend[b.id]);}}
    for(const auto&[r,s]:starts)fn.liveIntervals.push_back({r,types.contains(r)?types[r]:(r<fn.virtualRegisterTypes.size()?fn.virtualRegisterTypes[r]:ir::Type::i64Type()),s,ends.contains(r)?ends[r]:s});
    std::sort(fn.liveIntervals.begin(),fn.liveIntervals.end(),[](const auto&a,const auto&b){return a.start==b.start?a.reg<b.reg:a.start<b.start;});
}
bool planCallFrame(const std::vector<ir::Type>& types,const TargetDescription& target,CallFrameLayout& layout,std::vector<std::string>& errors){
    layout={};errors.clear();layout.alignment=std::max<std::size_t>(1,target.stackAlignment);layout.shadowSpaceBytes=target.shadowSpaceSize;
    std::size_t stackIndex=0;std::size_t intIndex=0,floatIndex=0;
    for(std::size_t i=0;i<types.size();++i){const auto& type=types[i];if(type.kind!=ir::TypeKind::Bool&&type.kind!=ir::TypeKind::I64&&type.kind!=ir::TypeKind::F64){errors.push_back("unsupported argument type '"+ir::typeName(type)+"'");continue;}
        ArgumentLocation loc;loc.index=i;loc.type=type;
        if(target.callingConvention==CallingConvention::MicrosoftX64){if(i<4){const auto& pool=type.kind==ir::TypeKind::F64?target.floatingArgumentRegisters:target.integerArgumentRegisters;if(i<pool.size())loc.physicalRegister=pool[i];else errors.push_back("target has an incomplete Microsoft x64 argument register set");}else{loc.onStack=true;loc.stackOffset=target.shadowSpaceSize+stackIndex*8;++stackIndex;}}
        else {auto& index=type.kind==ir::TypeKind::F64?floatIndex:intIndex;const auto& pool=type.kind==ir::TypeKind::F64?target.floatingArgumentRegisters:target.integerArgumentRegisters;if(index<pool.size())loc.physicalRegister=pool[index++];else{loc.onStack=true;loc.stackOffset=stackIndex*8;++stackIndex;}}
        layout.arguments.push_back(std::move(loc));
    }
    layout.stackArgumentBytes=stackIndex*8;const auto raw=layout.shadowSpaceBytes+layout.stackArgumentBytes;layout.outgoingBytes=(raw+layout.alignment-1)/layout.alignment*layout.alignment;return errors.empty();
}

bool allocateRegisters(const MachineFunction& function, const TargetDescription& target,
                       RegisterAllocation& allocation, RegisterAllocationReport& report) {
    allocation = {};
    report = {};
    allocation.functionName = function.name;
    allocation.targetTriple = target.triple;
    report.virtualRegisters = function.virtualRegisterTypes.size();

    std::vector<std::string> integerRegisters, floatingRegisters;
    auto addRegister = [&](const std::string& name) {
        if (name == "rbp" || name == "rsp") return;
        auto& pool = name.starts_with("xmm") ? floatingRegisters : integerRegisters;
        if (std::find(pool.begin(), pool.end(), name) == pool.end()) pool.push_back(name);
    };
    for (const auto& name : target.callerSavedRegisters) addRegister(name);
    for (const auto& name : target.calleeSavedRegisters) addRegister(name);

    std::vector<LiveInterval> intervals = function.liveIntervals;
    std::vector<std::size_t> callPositions;std::size_t instructionPosition=0;for(const auto& block:function.blocks)for(const auto& instruction:block.instructions){if(instruction.opcode==MachineOpcode::Call||instruction.opcode==MachineOpcode::ExternalCall)callPositions.push_back(instructionPosition);++instructionPosition;}
    std::sort(intervals.begin(), intervals.end(), [](const auto& a, const auto& b) {
        if (a.start != b.start) return a.start < b.start;
        if (a.end != b.end) return a.end < b.end;
        return a.reg < b.reg;
    });
    std::unordered_set<VirtualRegister> seen;
    for (const auto& interval : intervals) {
        if (interval.reg >= function.virtualRegisterTypes.size()) {
            report.errors.push_back("live interval references an unknown virtual register");
            continue;
        }
        if (!seen.insert(interval.reg).second) report.errors.push_back("duplicate live interval for virtual register %v" + std::to_string(interval.reg));
        if (interval.end < interval.start) report.errors.push_back("live interval has end before start");
        if (!(interval.type == function.virtualRegisterTypes[interval.reg])) report.errors.push_back("live interval type disagrees with virtual-register type table");
    }
    if (!report.errors.empty()) return false;

    struct Active { std::size_t assignmentIndex; std::size_t end; std::string physical; bool floating; };
    std::vector<Active> active;
    auto makeSpill = [&](const LiveInterval& interval) {
        RegisterAssignment assignment;
        assignment.reg = interval.reg;
        assignment.spilled = true;
        const auto layout = scalarTypeLayout(interval.type, target);
        if (!layout) {
            report.errors.push_back("no stack layout for spilled type '" + ir::typeName(interval.type) + "'");
            return;
        }
        assignment.size = layout->size;
        assignment.alignment = layout->alignment;
        allocation.assignments.push_back(std::move(assignment));
        ++report.spilledRegisters;
    };

    for (const auto& interval : intervals) {
        const bool floating = interval.type.kind == ir::TypeKind::F64;
        auto& allPool = floating ? floatingRegisters : integerRegisters;
        const bool liveAcrossCall=std::any_of(callPositions.begin(),callPositions.end(),[&](std::size_t p){return interval.start<p&&p<interval.end;});
        std::vector<std::string> safePool;if(liveAcrossCall){for(const auto& reg:allPool)if(std::find(target.calleeSavedRegisters.begin(),target.calleeSavedRegisters.end(),reg)!=target.calleeSavedRegisters.end())safePool.push_back(reg);}
        const auto& pool=liveAcrossCall?safePool:allPool;
        for (std::size_t i = 0; i < active.size();) {
            if (active[i].floating == floating && active[i].end < interval.start) active.erase(active.begin() + static_cast<std::ptrdiff_t>(i));
            else ++i;
        }
        std::unordered_set<std::string> occupied;
        for (const auto& item : active) if (item.floating == floating) occupied.insert(item.physical);
        auto free = std::find_if(pool.begin(), pool.end(), [&](const auto& reg) { return !occupied.contains(reg); });
        if (free != pool.end()) {
            RegisterAssignment assignment;
            assignment.reg = interval.reg;
            assignment.physicalRegister = *free;
            allocation.assignments.push_back(std::move(assignment));
            active.push_back({allocation.assignments.size() - 1, interval.end, *free, floating});
            ++report.physicalAssignments;
            continue;
        }

        auto victim = active.end();
        for (auto it = active.begin(); it != active.end(); ++it) {
            if (it->floating != floating) continue;
            if (victim == active.end() || it->end > victim->end) victim = it;
        }
        if (victim != active.end() && victim->end > interval.end) {
            auto& oldAssignment = allocation.assignments[victim->assignmentIndex];
            const std::string recycled = victim->physical;
            const auto oldType = function.virtualRegisterTypes[oldAssignment.reg];
            const auto oldLayout = scalarTypeLayout(oldType, target);
            if (!oldLayout) { report.errors.push_back("no stack layout for spilled type '" + ir::typeName(oldType) + "'"); return false; }
            oldAssignment.spilled = true;
            oldAssignment.physicalRegister.clear();
            oldAssignment.size = oldLayout->size;
            oldAssignment.alignment = oldLayout->alignment;
            ++report.spilledRegisters;
            if (report.physicalAssignments > 0) --report.physicalAssignments;
            const auto index = victim->assignmentIndex;
            active.erase(victim);
            RegisterAssignment assignment;
            assignment.reg = interval.reg;
            assignment.physicalRegister = recycled;
            allocation.assignments.push_back(std::move(assignment));
            active.push_back({allocation.assignments.size() - 1, interval.end, recycled, floating});
            (void)index;
            ++report.physicalAssignments;
        } else {
            makeSpill(interval);
        }
    }
    if (!report.errors.empty()) return false;

    std::size_t offset = 0;
    std::size_t slot = 0;
    for (auto& assignment : allocation.assignments) {
        if (!assignment.spilled) continue;
        const std::size_t align = std::max<std::size_t>(1, assignment.alignment);
        offset = (offset + align - 1) / align * align;
        assignment.stackOffset = offset;
        assignment.spillSlot = slot++;
        offset += assignment.size;
    }
    allocation.spillSlotCount = slot;
    const std::size_t stackAlignment = std::max<std::size_t>(1, target.stackAlignment);
    allocation.spillAreaSize = (offset + stackAlignment - 1) / stackAlignment * stackAlignment;

    for (const auto& assignment : allocation.assignments) {
        if (assignment.spilled) continue;
        if (std::find(target.calleeSavedRegisters.begin(), target.calleeSavedRegisters.end(), assignment.physicalRegister) != target.calleeSavedRegisters.end() &&
            std::find(allocation.usedCalleeSavedRegisters.begin(), allocation.usedCalleeSavedRegisters.end(), assignment.physicalRegister) == allocation.usedCalleeSavedRegisters.end())
            allocation.usedCalleeSavedRegisters.push_back(assignment.physicalRegister);
    }
    std::sort(allocation.assignments.begin(), allocation.assignments.end(), [](const auto& a, const auto& b) { return a.reg < b.reg; });
    std::sort(allocation.usedCalleeSavedRegisters.begin(), allocation.usedCalleeSavedRegisters.end());
    return true;
}

const char* machineOpcodeName(MachineOpcode op)noexcept{switch(op){case MachineOpcode::Copy:return"copy";case MachineOpcode::LoadImmediate:return"const";case MachineOpcode::Add:return"add";case MachineOpcode::Subtract:return"sub";case MachineOpcode::Multiply:return"mul";case MachineOpcode::Divide:return"div";case MachineOpcode::Modulo:return"mod";case MachineOpcode::Not:return"not";case MachineOpcode::Equal:return"cmp.eq";case MachineOpcode::NotEqual:return"cmp.ne";case MachineOpcode::Less:return"cmp.lt";case MachineOpcode::LessEqual:return"cmp.le";case MachineOpcode::Greater:return"cmp.gt";case MachineOpcode::GreaterEqual:return"cmp.ge";case MachineOpcode::Call:return"call";case MachineOpcode::ExternalCall:return"call.external";case MachineOpcode::Branch:return"br";case MachineOpcode::ConditionalBranch:return"br.cond";case MachineOpcode::Return:return"ret";}return"unknown";}
void dumpMachineIR(const MachineModule&m,std::ostream&out){out<<"machine.module \""<<m.name<<"\" target=\""<<m.targetTriple<<"\"\n";for(const auto&f:m.functions){out<<"\nfunc @"<<f.name<<"(";for(std::size_t i=0;i<f.parameters.size();++i){if(i)out<<", ";out<<"%v"<<f.parameters[i];if(f.parameters[i]<f.virtualRegisterTypes.size())out<<":"<<ir::typeName(f.virtualRegisterTypes[f.parameters[i]]);}out<<") -> "<<ir::typeName(f.returnType)<<" {\n";for(const auto&b:f.blocks){out<<b.name<<" ["<<b.id<<"]:\n";for(const auto&i:b.instructions){out<<"  ";if(i.result){out<<"%v"<<*i.result;if(*i.result<f.virtualRegisterTypes.size())out<<":"<<ir::typeName(f.virtualRegisterTypes[*i.result]);out<<" = ";}out<<machineOpcodeName(i.opcode);if(i.opcode==MachineOpcode::Call||i.opcode==MachineOpcode::ExternalCall)out<<" @"<<i.symbol;for(const auto&o:i.operands){out<<" ";if(auto*r=std::get_if<VirtualRegister>(&o))out<<"%v"<<*r;else std::visit([&](const auto&v){using T=std::decay_t<decltype(v)>;if constexpr(std::is_same_v<T,bool>)out<<(v?"true":"false");else out<<v;},std::get<MachineImmediate>(o).value);}for(auto t:i.targets)out<<" bb"<<t;out<<"\n";}}out<<"  ; live intervals\n";for(const auto&v:f.liveIntervals)out<<"  ; %v"<<v.reg<<" : "<<ir::typeName(v.type)<<" ["<<v.start<<".."<<v.end<<"]\n";out<<"}\n";}}
} // namespace orbit::backend
