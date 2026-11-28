#pragma once
#include "orbit/backend/target.hpp"
#include "orbit/ir/ir.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <variant>
#include <vector>
namespace orbit::backend {
using VirtualRegister = std::uint32_t;
using MachineBlockId = std::uint32_t;
struct MachineImmediate { std::variant<std::int64_t, double, bool> value; };
using MachineOperand = std::variant<VirtualRegister, MachineImmediate>;
enum class MachineOpcode { Copy, LoadImmediate, Add, Subtract, Multiply, Divide, Modulo, Not, Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual, Call, ExternalCall, Branch, ConditionalBranch, Return };
struct MachineInstruction { MachineOpcode opcode{MachineOpcode::Return}; std::optional<VirtualRegister> result; ir::Type resultType{ir::Type::voidType()}; std::vector<MachineOperand> operands; std::vector<MachineBlockId> targets; std::string symbol; };
struct MachineBasicBlock { MachineBlockId id{0}; std::string name; std::vector<MachineInstruction> instructions; };
struct LiveInterval { VirtualRegister reg{0}; ir::Type type; std::size_t start{0}; std::size_t end{0}; };
struct MachineFunction { std::string name; ir::Type returnType{ir::Type::voidType()}; std::vector<VirtualRegister> parameters; std::vector<ir::Type> virtualRegisterTypes; std::vector<MachineBasicBlock> blocks; std::vector<LiveInterval> liveIntervals; };
struct MachineModule { std::string name; std::string targetTriple; std::vector<ir::ExternalFunctionDefinition> externalFunctions; std::vector<MachineFunction> functions; };
struct MachineLoweringReport { std::size_t functionsLowered{0}; std::size_t instructionsLowered{0}; std::size_t phiNodesEliminated{0}; std::size_t edgesSplit{0}; std::size_t virtualRegisters{0}; std::vector<std::string> errors; };

struct ArgumentLocation { std::size_t index{0}; ir::Type type; std::string physicalRegister; bool onStack{false}; std::size_t stackOffset{0}; };
struct CallFrameLayout { std::vector<ArgumentLocation> arguments; std::size_t shadowSpaceBytes{0}; std::size_t stackArgumentBytes{0}; std::size_t outgoingBytes{0}; std::size_t alignment{16}; };
bool planCallFrame(const std::vector<ir::Type>& argumentTypes, const TargetDescription& target, CallFrameLayout& layout, std::vector<std::string>& errors);

struct RegisterAssignment {
    VirtualRegister reg{0};
    std::string physicalRegister;
    bool spilled{false};
    std::size_t spillSlot{0};
    std::size_t stackOffset{0};
    std::size_t size{0};
    std::size_t alignment{1};
};
struct RegisterAllocation {
    std::string functionName;
    std::string targetTriple;
    std::vector<RegisterAssignment> assignments;
    std::vector<std::string> usedCalleeSavedRegisters;
    std::size_t spillSlotCount{0};
    std::size_t spillAreaSize{0};
};
struct RegisterAllocationReport {
    std::size_t virtualRegisters{0};
    std::size_t physicalAssignments{0};
    std::size_t spilledRegisters{0};
    std::vector<std::string> errors;
};

bool verifyMachineIR(const MachineModule& module, std::vector<std::string>& errors);
bool lowerToMachineIR(const ir::Module& input, const TargetDescription& target, MachineModule& output, MachineLoweringReport& report);
void computeLiveIntervals(MachineFunction& function);
bool allocateRegisters(const MachineFunction& function, const TargetDescription& target,
                       RegisterAllocation& allocation, RegisterAllocationReport& report);
const char* machineOpcodeName(MachineOpcode opcode) noexcept;
void dumpMachineIR(const MachineModule& module, std::ostream& out);
} // namespace orbit::backend
