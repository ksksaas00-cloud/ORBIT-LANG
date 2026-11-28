#include "orbit/backend/machine_ir.hpp"
#include "orbit/ir/ir.hpp"
#include <cassert>
#include <algorithm>
#include <cstdint>
#include <sstream>

using namespace orbit;

int main() {
    auto target = backend::findTarget("x86_64-windows-gnu");
    assert(target);

    ir::Builder builder("machine_phi_test");
    ir::Value flag{0, ir::Type::boolType(), "flag"};
    builder.addFunction("choose", ir::Type::i64Type(), {flag});
    const auto entry = builder.addBlock("entry");
    const auto yes = builder.addBlock("if.then");
    const auto no = builder.addBlock("if.else");
    const auto merge = builder.addBlock("if.merge");

    builder.setInsertPoint(entry);
    builder.emit(ir::Opcode::ConditionalBranch, {ir::ValueRef{0}}, {yes, no});
    builder.setInsertPoint(yes);
    auto twenty = builder.emitValue(ir::Opcode::Constant, ir::Type::i64Type(),
        {ir::Constant{ir::Type::i64Type(), std::int64_t{20}}});
    builder.emit(ir::Opcode::Branch, {}, {merge});
    builder.setInsertPoint(no);
    auto thirty = builder.emitValue(ir::Opcode::Constant, ir::Type::i64Type(),
        {ir::Constant{ir::Type::i64Type(), std::int64_t{30}}});
    builder.emit(ir::Opcode::Branch, {}, {merge});
    builder.setInsertPoint(merge);
    auto selected = builder.emitPhi(ir::Type::i64Type(), {{yes, ir::ValueRef{twenty.id}}, {no, ir::ValueRef{thirty.id}}});
    auto one = builder.emitValue(ir::Opcode::Constant, ir::Type::i64Type(),
        {ir::Constant{ir::Type::i64Type(), std::int64_t{1}}});
    auto sum = builder.emitValue(ir::Opcode::Add, ir::Type::i64Type(),
        {ir::ValueRef{selected.id}, ir::ValueRef{one.id}});
    builder.emit(ir::Opcode::Return, {ir::ValueRef{sum.id}});
    auto module = std::move(builder).finish();

    std::vector<ir::VerificationError> verifyErrors;
    assert(ir::verify(module, verifyErrors));

    backend::MachineModule machine;
    backend::MachineLoweringReport report;
    assert(backend::lowerToMachineIR(module, *target, machine, report));
    assert(report.functionsLowered == 1);
    assert(report.phiNodesEliminated == 1);
    assert(report.edgesSplit == 2);
    assert(report.virtualRegisters >= 4);
    assert(machine.functions.size() == 1);
    assert(machine.functions.front().blocks.size() == 6);
    assert(!machine.functions.front().liveIntervals.empty());
    std::vector<std::string> machineErrors;
    assert(backend::verifyMachineIR(machine, machineErrors));
    assert(machineErrors.empty());

    std::ostringstream dump;
    backend::dumpMachineIR(machine, dump);
    const auto text = dump.str();
    assert(text.find("phi.edge.") != std::string::npos);
    assert(text.find("add") != std::string::npos);
    assert(text.find("live intervals") != std::string::npos);
    assert(text.find(" = phi") == std::string::npos);

    backend::RegisterAllocation allocation;
    backend::RegisterAllocationReport allocationReport;
    assert(backend::allocateRegisters(machine.functions.front(), *target, allocation, allocationReport));
    assert(allocationReport.virtualRegisters == machine.functions.front().virtualRegisterTypes.size());
    assert(allocationReport.spilledRegisters == 0);
    assert(allocation.assignments.size() == machine.functions.front().virtualRegisterTypes.size());

    // Force integer-register pressure and verify aligned spill-slot assignment.
    backend::MachineFunction pressure;
    pressure.name = "register_pressure";
    for (std::uint32_t i = 0; i < 20; ++i) {
        pressure.virtualRegisterTypes.push_back(ir::Type::i64Type());
        pressure.liveIntervals.push_back({i, ir::Type::i64Type(), 0, 100});
    }
    pressure.virtualRegisterTypes.push_back(ir::Type::f64Type());
    pressure.liveIntervals.push_back({20, ir::Type::f64Type(), 0, 100});
    assert(backend::allocateRegisters(pressure, *target, allocation, allocationReport));
    assert(allocationReport.spilledRegisters > 0);
    assert(allocation.spillSlotCount == allocationReport.spilledRegisters);
    assert(allocation.spillAreaSize % target->stackAlignment == 0);
    assert(allocation.assignments.size() == 21);
    assert(allocation.assignments.back().reg == 20);
    assert(allocation.assignments.back().physicalRegister.starts_with("xmm"));

    // Function calls survive lowering as explicit Machine IR call sites.
    ir::Builder callBuilder("machine_call_test");
    ir::Value parameter{0,ir::Type::i64Type(),"value"};
    callBuilder.addFunction("twice",ir::Type::i64Type(),{parameter});
    auto twiceEntry=callBuilder.addBlock("entry");callBuilder.setInsertPoint(twiceEntry);
    auto doubled=callBuilder.emitValue(ir::Opcode::Add,ir::Type::i64Type(),{ir::ValueRef{0},ir::ValueRef{0}});
    callBuilder.emit(ir::Opcode::Return,{ir::ValueRef{doubled.id}});
    callBuilder.addFunction("main",ir::Type::i64Type());auto mainEntry=callBuilder.addBlock("entry");callBuilder.setInsertPoint(mainEntry);
    auto input=callBuilder.emitValue(ir::Opcode::Constant,ir::Type::i64Type(),{ir::Constant{ir::Type::i64Type(),std::int64_t{21}}});
    auto called=callBuilder.emitValue(ir::Opcode::Call,ir::Type::i64Type(),{ir::ValueRef{input.id}},"twice");
    callBuilder.emit(ir::Opcode::Return,{ir::ValueRef{called.id}});
    auto callModule=std::move(callBuilder).finish();assert(ir::verify(callModule,verifyErrors));
    assert(backend::lowerToMachineIR(callModule,*target,machine,report));
    assert(machine.functions.size()==2);assert(backend::verifyMachineIR(machine,machineErrors));
    std::ostringstream callDump;backend::dumpMachineIR(machine,callDump);assert(callDump.str().find("call @twice")!=std::string::npos);

    ir::Module externalModule;externalModule.name="machine_external_call_test";externalModule.externalFunctions.push_back({"host_twice",ir::Type::i64Type(),{ir::Type::i64Type()},"c"});
    ir::Function externalMain;externalMain.name="main";externalMain.returnType=ir::Type::i64Type();ir::BasicBlock externalBlock{0,"entry",{}};
    externalBlock.instructions.push_back({ir::Opcode::Constant,ir::Value{0,ir::Type::i64Type(),"input"},{ir::Constant{ir::Type::i64Type(),std::int64_t{7}}}});
    ir::Instruction externalCall;externalCall.opcode=ir::Opcode::ExternalCall;externalCall.result=ir::Value{1,ir::Type::i64Type(),"host_result"};externalCall.operands={ir::ValueRef{0}};externalCall.symbol="host_twice";externalBlock.instructions.push_back(externalCall);
    externalBlock.instructions.push_back({ir::Opcode::Return,std::nullopt,{ir::ValueRef{1}}});externalMain.blocks.push_back(externalBlock);externalModule.functions.push_back(externalMain);
    assert(ir::verify(externalModule,verifyErrors));assert(backend::lowerToMachineIR(externalModule,*target,machine,report));assert(machine.externalFunctions.size()==1);assert(backend::verifyMachineIR(machine,machineErrors));
    std::ostringstream externalDump;backend::dumpMachineIR(machine,externalDump);assert(externalDump.str().find("call.external @host_twice")!=std::string::npos);

    backend::CallFrameLayout frame;std::vector<std::string> frameErrors;
    assert(backend::planCallFrame({ir::Type::i64Type(),ir::Type::f64Type(),ir::Type::i64Type(),ir::Type::f64Type(),ir::Type::i64Type()},*target,frame,frameErrors));
    assert(frame.arguments.size()==5);assert(frame.arguments[0].physicalRegister=="rcx");assert(frame.arguments[1].physicalRegister=="xmm1");assert(frame.arguments[2].physicalRegister=="r8");assert(frame.arguments[3].physicalRegister=="xmm3");assert(frame.arguments[4].onStack&&frame.arguments[4].stackOffset==32);assert(frame.shadowSpaceBytes==32);

    // A value live across a call must not remain in a caller-saved register.
    backend::MachineFunction acrossCall;acrossCall.name="live_across_call";acrossCall.virtualRegisterTypes={ir::Type::i64Type(),ir::Type::i64Type()};
    backend::MachineBasicBlock callBlock{0,"entry",{}};
    callBlock.instructions.push_back({backend::MachineOpcode::LoadImmediate,0,ir::Type::i64Type(),{backend::MachineImmediate{std::int64_t{5}}},{},{}});
    callBlock.instructions.push_back({backend::MachineOpcode::Call,std::nullopt,ir::Type::voidType(),{}, {},"callee"});
    callBlock.instructions.push_back({backend::MachineOpcode::Add,1,ir::Type::i64Type(),{backend::VirtualRegister{0},backend::MachineImmediate{std::int64_t{1}}},{},{}});
    callBlock.instructions.push_back({backend::MachineOpcode::Return,std::nullopt,ir::Type::voidType(),{backend::VirtualRegister{1}},{},{}});
    acrossCall.blocks.push_back(callBlock);backend::computeLiveIntervals(acrossCall);
    assert(backend::allocateRegisters(acrossCall,*target,allocation,allocationReport));
    auto liveAssignment=std::find_if(allocation.assignments.begin(),allocation.assignments.end(),[](const auto& a){return a.reg==0;});
    assert(liveAssignment!=allocation.assignments.end()&&!liveAssignment->spilled);
    assert(std::find(target->calleeSavedRegisters.begin(),target->calleeSavedRegisters.end(),liveAssignment->physicalRegister)!=target->calleeSavedRegisters.end());

    // A string value is intentionally rejected by the first scalar Machine IR subset.
    ir::Builder unsupportedBuilder("machine_unsupported_test");
    unsupportedBuilder.addFunction("main", ir::Type::stringType());
    const auto unsupportedEntry = unsupportedBuilder.addBlock("entry");
    (void)unsupportedEntry;
    auto stringValue = unsupportedBuilder.emitValue(ir::Opcode::Constant, ir::Type::stringType(),
        {ir::Constant{ir::Type::stringType(), std::string("hello")}});
    unsupportedBuilder.emit(ir::Opcode::Return, {ir::ValueRef{stringValue.id}});
    auto unsupportedModule = std::move(unsupportedBuilder).finish();
    assert(!backend::lowerToMachineIR(unsupportedModule, *target, machine, report));
    assert(!report.errors.empty());
    return 0;
}
