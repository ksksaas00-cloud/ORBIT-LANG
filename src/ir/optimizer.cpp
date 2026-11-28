#include "orbit/ir/optimizer.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <variant>

namespace orbit::ir {
namespace {
using ConstantMap = std::unordered_map<ValueId, Constant>;

bool isComparison(Opcode op) {
    return op == Opcode::Equal || op == Opcode::NotEqual || op == Opcode::Less ||
           op == Opcode::LessEqual || op == Opcode::Greater || op == Opcode::GreaterEqual;
}

bool isPure(const Instruction& instruction) {
    if(instruction.opcode==Opcode::IntrinsicCall) { const auto& n=instruction.symbol; return n=="sin"||n=="cos"||n=="tan"||n=="asin"||n=="acos"||n=="atan"||n=="log"||n=="log10"||n=="exp"||n=="sqrt"||n=="abs"||n=="floor"||n=="ceil"||n=="round"||n=="pow"||n=="min"||n=="max"||n=="atan2"||n=="hypot"||n=="degrees"||n=="radians"; }
    switch (instruction.opcode) {
    case Opcode::Constant: case Opcode::Add: case Opcode::Subtract:
    case Opcode::Multiply: case Opcode::Divide: case Opcode::Modulo: case Opcode::Not:
    case Opcode::Equal: case Opcode::NotEqual: case Opcode::Less: case Opcode::LessEqual:
    case Opcode::Greater: case Opcode::GreaterEqual: case Opcode::Alloca: case Opcode::Length:
    case Opcode::StringGet: case Opcode::EnumCreate: case Opcode::StructCreate: case Opcode::FieldGet:
    case Opcode::Phi: case Opcode::IntToFloat: case Opcode::FloatToInt:
        return true;
    default: return false;
    }
}

bool fold(const Instruction& instruction, Constant& result) {
    if (instruction.opcode == Opcode::Constant && instruction.operands.size() == 1) {
        if (const auto* c = std::get_if<Constant>(&instruction.operands[0])) { result = *c; return true; }
        return false;
    }
    if (instruction.opcode == Opcode::Not && instruction.operands.size() == 1) {
        const auto* c = std::get_if<Constant>(&instruction.operands[0]);
        if (!c || !std::holds_alternative<bool>(c->value)) return false;
        result = {Type::boolType(), !std::get<bool>(c->value)}; return true;
    }
    if ((instruction.opcode==Opcode::IntToFloat||instruction.opcode==Opcode::FloatToInt)&&instruction.operands.size()==1) {
        const auto* c=std::get_if<Constant>(&instruction.operands.front()); if(!c)return false;
        if(instruction.opcode==Opcode::IntToFloat&&c->type.kind==TypeKind::I64){result={Type::f64Type(),static_cast<double>(std::get<std::int64_t>(c->value))};return true;}
        if(instruction.opcode==Opcode::FloatToInt&&c->type.kind==TypeKind::F64){double x=std::get<double>(c->value);long double w=static_cast<long double>(x);if(!std::isfinite(x)||w<static_cast<long double>(std::numeric_limits<std::int64_t>::min())||w>=static_cast<long double>(std::numeric_limits<std::int64_t>::max()))return false;result={Type::i64Type(),static_cast<std::int64_t>(x)};return true;} return false;
    }
    if(instruction.opcode==Opcode::IntrinsicCall){std::vector<double>a;for(const auto&o:instruction.operands){auto*c=std::get_if<Constant>(&o);if(!c)return false;if(c->type.kind==TypeKind::F64)a.push_back(std::get<double>(c->value));else if(c->type.kind==TypeKind::I64)a.push_back(static_cast<double>(std::get<std::int64_t>(c->value)));else return false;}const auto&n=instruction.symbol;double v=0;if(a.size()==1){double x=a[0];if(n=="sin")v=std::sin(x);else if(n=="cos")v=std::cos(x);else if(n=="tan")v=std::tan(x);else if(n=="asin")v=std::asin(x);else if(n=="acos")v=std::acos(x);else if(n=="atan")v=std::atan(x);else if(n=="log")v=std::log(x);else if(n=="log10")v=std::log10(x);else if(n=="exp")v=std::exp(x);else if(n=="sqrt")v=std::sqrt(x);else if(n=="abs")v=std::abs(x);else if(n=="degrees")v=x*(180.0/3.14159265358979323846);else if(n=="radians")v=x*(3.14159265358979323846/180.0);else if(n=="floor"||n=="ceil"||n=="round"){v=n=="floor"?std::floor(x):(n=="ceil"?std::ceil(x):std::round(x));long double w=static_cast<long double>(v);if(!std::isfinite(v)||w<static_cast<long double>(std::numeric_limits<std::int64_t>::min())||w>=static_cast<long double>(std::numeric_limits<std::int64_t>::max()))return false;result={Type::i64Type(),static_cast<std::int64_t>(v)};return true;}else return false;}else if(a.size()==2){if(n=="pow")v=std::pow(a[0],a[1]);else if(n=="min")v=std::min(a[0],a[1]);else if(n=="max")v=std::max(a[0],a[1]);else if(n=="atan2")v=std::atan2(a[0],a[1]);else if(n=="hypot")v=std::hypot(a[0],a[1]);else return false;}else return false;if(!std::isfinite(v))return false;result={Type::f64Type(),v};return true;}
    if (instruction.operands.size() != 2) return false;
    const auto* a = std::get_if<Constant>(&instruction.operands[0]);
    const auto* b = std::get_if<Constant>(&instruction.operands[1]);
    if (!a || !b || a->type != b->type) return false;

    if (a->type.kind == TypeKind::I64) {
        const auto x = std::get<std::int64_t>(a->value), y = std::get<std::int64_t>(b->value);
        std::int64_t value{};
        bool comparison = false, boolean = false;
        switch (instruction.opcode) {
        case Opcode::Add:
            if ((y > 0 && x > std::numeric_limits<std::int64_t>::max() - y) ||
                (y < 0 && x < std::numeric_limits<std::int64_t>::min() - y)) return false;
            value = x + y; break;
        case Opcode::Subtract:
            if ((y < 0 && x > std::numeric_limits<std::int64_t>::max() + y) ||
                (y > 0 && x < std::numeric_limits<std::int64_t>::min() + y)) return false;
            value = x - y; break;
        case Opcode::Multiply: {
            if (x != 0 && y != 0) {
                if (x == -1 && y == std::numeric_limits<std::int64_t>::min()) return false;
                if (y == -1 && x == std::numeric_limits<std::int64_t>::min()) return false;
                if (x > 0 ? (y > 0 ? x > std::numeric_limits<std::int64_t>::max() / y
                                    : y < std::numeric_limits<std::int64_t>::min() / x)
                          : (y > 0 ? x < std::numeric_limits<std::int64_t>::min() / y
                                    : x < std::numeric_limits<std::int64_t>::max() / y)) return false;
            }
            value = x * y; break;
        }
        case Opcode::Divide:
            if (y == 0 || (x == std::numeric_limits<std::int64_t>::min() && y == -1)) return false;
            value = x / y; break;
        case Opcode::Modulo:
            if (y == 0 || (x == std::numeric_limits<std::int64_t>::min() && y == -1)) return false;
            value = x % y; break;
        case Opcode::Equal: boolean = x == y; comparison = true; break;
        case Opcode::NotEqual: boolean = x != y; comparison = true; break;
        case Opcode::Less: boolean = x < y; comparison = true; break;
        case Opcode::LessEqual: boolean = x <= y; comparison = true; break;
        case Opcode::Greater: boolean = x > y; comparison = true; break;
        case Opcode::GreaterEqual: boolean = x >= y; comparison = true; break;
        default: return false;
        }
        result = comparison ? Constant{Type::boolType(), boolean} : Constant{Type::i64Type(), value};
        return true;
    }
    if (a->type.kind == TypeKind::F64) {
        const double x = std::get<double>(a->value), y = std::get<double>(b->value);
        double value{}; bool comparison = false, boolean = false;
        switch (instruction.opcode) {
        case Opcode::Add: value = x + y; break;
        case Opcode::Subtract: value = x - y; break;
        case Opcode::Multiply: value = x * y; break;
        case Opcode::Divide: if (y == 0.0) return false; value = x / y; break;
        case Opcode::Equal: boolean = x == y; comparison = true; break;
        case Opcode::NotEqual: boolean = x != y; comparison = true; break;
        case Opcode::Less: boolean = x < y; comparison = true; break;
        case Opcode::LessEqual: boolean = x <= y; comparison = true; break;
        case Opcode::Greater: boolean = x > y; comparison = true; break;
        case Opcode::GreaterEqual: boolean = x >= y; comparison = true; break;
        default: return false;
        }
        if (!comparison && !std::isfinite(value)) return false;
        result = comparison ? Constant{Type::boolType(), boolean} : Constant{Type::f64Type(), value};
        return true;
    }
    if (a->type.kind == TypeKind::Bool && isComparison(instruction.opcode)) {
        const bool x = std::get<bool>(a->value), y = std::get<bool>(b->value);
        bool value{};
        switch (instruction.opcode) {
        case Opcode::Equal: value = x == y; break;
        case Opcode::NotEqual: value = x != y; break;
        default: return false;
        }
        result = {Type::boolType(), value}; return true;
    }
    if (a->type.kind == TypeKind::String) {
        const auto& x = std::get<std::string>(a->value);
        const auto& y = std::get<std::string>(b->value);
        if (instruction.opcode == Opcode::Add) { result = {Type::stringType(), x + y}; return true; }
        bool value{};
        switch (instruction.opcode) {
        case Opcode::Equal: value = x == y; break;
        case Opcode::NotEqual: value = x != y; break;
        case Opcode::Less: value = x < y; break;
        case Opcode::LessEqual: value = x <= y; break;
        case Opcode::Greater: value = x > y; break;
        case Opcode::GreaterEqual: value = x >= y; break;
        default: return false;
        }
        result = {Type::boolType(), value}; return true;
    }
    return false;
}

void countUses(const Function& function, std::unordered_map<ValueId, std::size_t>& uses) {
    for(const auto& block:function.blocks) for(const auto& instruction:block.instructions){
        for(const auto& operand:instruction.operands) if(const auto* ref=std::get_if<ValueRef>(&operand)) ++uses[ref->id];
        for(const auto& incoming:instruction.incoming) if(const auto* ref=std::get_if<ValueRef>(&incoming.value)) ++uses[ref->id];
    }
}
}

bool optimize(Module& module, OptimizationReport& report) {
    report = {};
    std::vector<VerificationError> verification;
    if (!verify(module, verification)) {
        for (const auto& error : verification)
            report.errors.push_back(error.function + ": " + error.block + ": " + error.message);
        return false;
    }

    Module candidate = module;
    for (auto& function : candidate.functions) {
        ConstantMap constants;
        for (auto& block : function.blocks) {
            for (auto& instruction : block.instructions) {
                for (auto& operand : instruction.operands) {
                    if (auto* ref = std::get_if<ValueRef>(&operand)) {
                        const auto found = constants.find(ref->id);
                        if (found != constants.end()) operand = found->second;
                    }
                }
                for(auto& incoming:instruction.incoming) if(auto* ref=std::get_if<ValueRef>(&incoming.value)){auto found=constants.find(ref->id);if(found!=constants.end())incoming.value=found->second;}
                if (instruction.opcode == Opcode::ConditionalBranch && instruction.operands.size() == 1 &&
                    instruction.targets.size() == 2) {
                    if (const auto* condition = std::get_if<Constant>(&instruction.operands.front());
                        condition && condition->type.kind == TypeKind::Bool) {
                        const auto target = std::get<bool>(condition->value) ? instruction.targets[0] : instruction.targets[1];
                        instruction.opcode = Opcode::Branch;
                        instruction.operands.clear();
                        instruction.targets = {target};
                        ++report.branchesSimplified;
                    }
                }
                if(instruction.opcode==Opcode::Phi&&instruction.result&&!instruction.incoming.empty()){
                    const auto* first=std::get_if<Constant>(&instruction.incoming.front().value); bool same=first!=nullptr;
                    for(std::size_t k=1;k<instruction.incoming.size()&&same;++k){const auto* c=std::get_if<Constant>(&instruction.incoming[k].value);same=c&&c->type==first->type&&c->value==first->value;}
                    if(same&&first->type==instruction.result->type){const Constant foldedPhi=*first;instruction.opcode=Opcode::Constant;instruction.operands={foldedPhi};instruction.incoming.clear();constants[instruction.result->id]=foldedPhi;++report.constantsFolded;}
                }
                if (instruction.result && instruction.opcode != Opcode::Constant) {
                    Constant folded{instruction.result->type, std::int64_t{0}};
                    if (fold(instruction, folded) && folded.type == instruction.result->type) {
                        instruction.opcode = Opcode::Constant;
                        instruction.operands = {std::move(folded)};
                        instruction.targets.clear();
                        instruction.symbol.clear();
                        constants[instruction.result->id] = std::get<Constant>(instruction.operands.front());
                        ++report.constantsFolded;
                    }
                } else if (instruction.opcode == Opcode::Constant && instruction.result && instruction.operands.size() == 1) {
                    if (const auto* c = std::get_if<Constant>(&instruction.operands.front()))
                        constants[instruction.result->id] = *c;
                }
            }
        }

        // Iterative local/global use-count DCE. Only pure instructions are removable;
        // calls, stores and terminators are intentionally preserved.
        bool changed = true;
        while (changed) {
            changed = false;
            std::unordered_map<ValueId, std::size_t> uses;
            countUses(function, uses);
            for (auto& block : function.blocks) {
                auto& code = block.instructions;
                for (auto it = code.begin(); it != code.end();) {
                    if (it->result && isPure(*it) && uses[it->result->id] == 0) {
                        it = code.erase(it);
                        ++report.instructionsRemoved;
                        changed = true;
                    } else ++it;
                }
            }
        }
    }

    verification.clear();
    if (!verify(candidate, verification)) {
        for (const auto& error : verification)
            report.errors.push_back("optimizer produced invalid IR: " + error.function + ": " + error.block + ": " + error.message);
        return false;
    }
    module = std::move(candidate);
    return true;
}

} // namespace orbit::ir
