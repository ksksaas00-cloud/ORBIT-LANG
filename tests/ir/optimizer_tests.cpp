#include "orbit/ir/optimizer.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <vector>
#include <variant>

int main() {
    using namespace orbit::ir;
    {
        Builder builder("folding");
        builder.addFunction("answer", Type::i64Type());
        const auto entry = builder.addBlock("entry");
        (void)entry;
        auto sum = builder.emitValue(Opcode::Add, Type::i64Type(), {
            Constant{Type::i64Type(), std::int64_t{20}},
            Constant{Type::i64Type(), std::int64_t{22}}});
        builder.emitValue(Opcode::Multiply, Type::i64Type(), {
            Constant{Type::i64Type(), std::int64_t{3}},
            Constant{Type::i64Type(), std::int64_t{7}}}); // dead pure instruction
        builder.emit(Opcode::Return, {ValueRef{sum.id}});
        Module module = std::move(builder).finish();
        OptimizationReport report;
        assert(optimize(module, report));
        assert(report.constantsFolded == 2);
        assert(report.instructionsRemoved == 2);
        assert(module.functions[0].blocks[0].instructions.size() == 1);
        const auto& ret = module.functions[0].blocks[0].instructions[0];
        assert(ret.opcode == Opcode::Return);
        assert(std::get<std::int64_t>(std::get<Constant>(ret.operands[0]).value) == 42);
        std::vector<VerificationError> errors;
        assert(verify(module, errors));
    }
    {
        Builder builder("branch_fold");
        builder.addFunction("choose", Type::i64Type());
        const auto entry = builder.addBlock("entry");
        const auto yes = builder.addBlock("yes");
        const auto no = builder.addBlock("no");
        builder.setInsertPoint(entry);
        builder.emit(Opcode::ConditionalBranch, {Constant{Type::boolType(), true}}, {yes, no});
        builder.setInsertPoint(yes);
        builder.emit(Opcode::Return, {Constant{Type::i64Type(), std::int64_t{1}}});
        builder.setInsertPoint(no);
        builder.emit(Opcode::Return, {Constant{Type::i64Type(), std::int64_t{0}}});
        Module module = std::move(builder).finish();
        OptimizationReport report;
        assert(optimize(module, report));
        assert(report.branchesSimplified == 1);
        const auto& branch = module.functions[0].blocks[0].instructions.back();
        assert(branch.opcode == Opcode::Branch);
        assert(branch.targets.size() == 1 && branch.targets[0] == yes);
    }
    {
        Builder builder("string_bool_fold");
        builder.addFunction("truth", Type::boolType());
        builder.addBlock("entry");
        auto text = builder.emitValue(Opcode::Add, Type::stringType(), {
            Constant{Type::stringType(), std::string("orbit ")},
            Constant{Type::stringType(), std::string("lang")}});
        auto equal = builder.emitValue(Opcode::Equal, Type::boolType(), {
            ValueRef{text.id}, Constant{Type::stringType(), std::string("orbit lang")}});
        auto negated = builder.emitValue(Opcode::Not, Type::boolType(), {ValueRef{equal.id}});
        builder.emit(Opcode::Return, {ValueRef{negated.id}});
        Module module = std::move(builder).finish();
        OptimizationReport report;
        assert(optimize(module, report));
        assert(report.constantsFolded >= 3);
        const auto& ret = module.functions[0].blocks[0].instructions.back();
        assert(ret.opcode == Opcode::Return);
        assert(std::get<bool>(std::get<Constant>(ret.operands[0]).value) == false);
    }
    {
        Builder builder("division_zero");
        builder.addFunction("safe", Type::i64Type());
        builder.addBlock("entry");
        auto quotient = builder.emitValue(Opcode::Divide, Type::i64Type(), {
            Constant{Type::i64Type(), std::int64_t{8}},
            Constant{Type::i64Type(), std::int64_t{0}}});
        builder.emit(Opcode::Return, {ValueRef{quotient.id}});
        Module module = std::move(builder).finish();
        OptimizationReport report;
        assert(optimize(module, report));
        assert(report.constantsFolded == 0);
        assert(module.functions[0].blocks[0].instructions.front().opcode == Opcode::Divide);
    }
    {
        Module invalid;
        invalid.name = "invalid";
        Function function;
        function.name = "broken";
        function.returnType = Type::i64Type();
        function.blocks.push_back({0, "entry", {}}); // missing terminator
        invalid.functions.push_back(function);
        OptimizationReport report;
        assert(!optimize(invalid, report));
        assert(!report.errors.empty());
        assert(invalid.functions[0].blocks[0].instructions.empty());
    }
    {
        Builder builder("preserve_aggregate_mutation");
        builder.addFunction("mutate", Type::voidType());
        builder.addBlock("entry");
        auto object = builder.emitValue(Opcode::StructCreate, Type::named(TypeKind::Struct, "Person"), {
            Constant{Type::i64Type(), std::int64_t{37}}}, "Person");
        builder.emit(Opcode::FieldSet, {
            ValueRef{object.id},
            Constant{Type::stringType(), std::string("age")},
            Constant{Type::i64Type(), std::int64_t{38}}});
        builder.emit(Opcode::Return);
        Module module = std::move(builder).finish();
        module.structTypes.push_back({"Person", {{"age", Type::i64Type()}}});
        OptimizationReport report;
        assert(optimize(module, report));
        const auto& instructions = module.functions[0].blocks[0].instructions;
        assert(instructions.size() == 3);
        assert(instructions[0].opcode == Opcode::StructCreate);
        assert(instructions[1].opcode == Opcode::FieldSet);
        assert(instructions[2].opcode == Opcode::Return);
    }
    {
        Builder b("phi_fold"); b.addFunction("choose",Type::i64Type(),{Value{0,Type::boolType(),"condition"}});
        auto e=b.addBlock("entry"), l=b.addBlock("left"), r=b.addBlock("right"), m=b.addBlock("merge");
        b.setInsertPoint(e); b.emit(Opcode::ConditionalBranch,{ValueRef{0}},{l,r});
        b.setInsertPoint(l); b.emit(Opcode::Branch,{},{m}); b.setInsertPoint(r); b.emit(Opcode::Branch,{},{m});
        b.setInsertPoint(m); auto v=b.emitPhi(Type::i64Type(),{PhiIncoming{l,Constant{Type::i64Type(),std::int64_t{7}}},PhiIncoming{r,Constant{Type::i64Type(),std::int64_t{7}}}}); b.emit(Opcode::Return,{ValueRef{v.id}});
        Module mod=std::move(b).finish(); OptimizationReport rep; assert(optimize(mod,rep)); assert(rep.constantsFolded>=1);
        const auto& ret=mod.functions[0].blocks.back().instructions.back(); assert(std::get<std::int64_t>(std::get<Constant>(ret.operands[0]).value)==7);
    }
    {
        Builder b("math_fold"); b.addFunction("main",Type::f64Type()); b.addBlock("entry");
        auto sn=b.emitValue(Opcode::IntrinsicCall,Type::f64Type(),{Constant{Type::f64Type(),0.0}},"sin");
        auto cs=b.emitValue(Opcode::IntrinsicCall,Type::f64Type(),{Constant{Type::f64Type(),0.0}},"cos");
        auto sum=b.emitValue(Opcode::Add,Type::f64Type(),{ValueRef{sn.id},ValueRef{cs.id}}); b.emit(Opcode::Return,{ValueRef{sum.id}});
        Module mod=std::move(b).finish(); OptimizationReport rep; assert(optimize(mod,rep)); assert(rep.constantsFolded>=3);
        assert(std::get<double>(std::get<Constant>(mod.functions[0].blocks[0].instructions.back().operands[0]).value)==1.0);
    }
    {
        Builder builder("overflow_safe");
        builder.addFunction("overflow", Type::i64Type());
        builder.addBlock("entry");
        auto sum = builder.emitValue(Opcode::Add, Type::i64Type(), {
            Constant{Type::i64Type(), std::numeric_limits<std::int64_t>::max()},
            Constant{Type::i64Type(), std::int64_t{1}}});
        builder.emit(Opcode::Return, {ValueRef{sum.id}});
        Module module = std::move(builder).finish();
        OptimizationReport report;
        assert(optimize(module, report));
        assert(report.constantsFolded == 0); // leave overflow semantics to the target/runtime
    }
}
