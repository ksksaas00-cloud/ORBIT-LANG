#pragma once

#include "orbit/ir/ir.hpp"
#include "orbit/ir/graphics_device.hpp"
#include "orbit/asset_engine.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <functional>
#include <unordered_map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace orbit::ir {

struct RuntimeArray;
struct RuntimeStruct;
struct RuntimeCell;
struct RuntimeEnum {
    std::string typeName;
    std::string variant;
    bool operator==(const RuntimeEnum&) const = default;
};

using RuntimePayload = std::variant<std::monostate, bool, std::int64_t, double,
                                    std::string, std::shared_ptr<RuntimeArray>,
                                    std::shared_ptr<RuntimeStruct>, RuntimeEnum,
                                    std::shared_ptr<RuntimeCell>>;

struct RuntimeValue {
    Type type;
    RuntimePayload payload;
};

struct RuntimeArray { std::vector<RuntimeValue> elements; };
struct RuntimeStruct { std::string typeName; std::vector<std::pair<std::string, RuntimeValue>> fields; };
struct RuntimeCell { std::optional<RuntimeValue> value; };

struct FunctionProfile {
    std::string name;
    std::uint64_t calls{0};
    std::uint64_t instructions{0};
    std::uint64_t inclusiveNanoseconds{0};
};

struct ExecutionOptions {
    std::ostream* output{nullptr};
    GraphicsDevice* graphics{nullptr};
    AssetEngine* assets{nullptr};
    std::size_t maxInstructions{1'000'000};
    std::size_t maxCallDepth{256};
    bool collectProfile{false}; // Detailed counters and timers are opt-in.
    // Explicit host registry for verified ExternalCall instructions. No ambient symbol lookup is performed.
    std::unordered_map<std::string, std::function<RuntimeValue(const std::vector<RuntimeValue>&, std::string&)>> externalFunctions;
};

struct ExecutionResult {
    bool success{false};
    RuntimeValue value{Type::voidType(), std::monostate{}};
    std::string error;
    std::string function;
    std::string block;
    std::size_t instructionIndex{0};
    SourceLocation location;
    std::size_t instructionsExecuted{0};
    std::uint64_t elapsedNanoseconds{0};
    std::vector<std::uint64_t> opcodeCounts;
    std::vector<FunctionProfile> functionProfiles;
};

// Executes verified ORBIT IR without invoking the source-language Interpreter.
// External calls are deliberately rejected until a typed host-function registry exists.
class Interpreter {
public:
    explicit Interpreter(ExecutionOptions options = {});
    ExecutionResult run(const Module& module, const std::string& entry = "main");

private:
    ExecutionOptions options_;
};

std::string runtimeValueToString(const RuntimeValue& value);

} // namespace orbit::ir
