#include "orbit/ir/ir.hpp"

#include <cassert>
#include <limits>
#include <sstream>
#include <stdexcept>

using namespace orbit::ir;

int main() {
    Module module;
    module.name = "ir_smoke";

    Function main;
    main.name = "main";
    main.returnType = Type::i64Type();
    BasicBlock entry;
    entry.id = 0;
    entry.name = "entry";

    Instruction constant;
    constant.opcode = Opcode::Constant;
    constant.result = Value{0, Type::i64Type(), "answer"};
    constant.operands.emplace_back(Constant{Type::i64Type(), std::int64_t{42}});
    entry.instructions.push_back(constant);

    Instruction ret;
    ret.opcode = Opcode::Return;
    ret.operands.emplace_back(ValueRef{0});
    entry.instructions.push_back(ret);
    main.blocks.push_back(entry);
    module.functions.push_back(main);

    std::vector<VerificationError> errors;
    assert(verify(module, errors));
    assert(errors.empty());

    std::ostringstream dumpText;
    dump(module, dumpText);
    assert(dumpText.str().find("module \"ir_smoke\"") != std::string::npos);
    assert(dumpText.str().find("%0 = const 42") != std::string::npos);
    assert(dumpText.str().find("ret %0") != std::string::npos);


    Builder builder("builder_smoke");
    builder.addFunction("main", Type::i64Type());
    const auto entryId = builder.addBlock("entry");
    const auto builtValue = builder.emitValue(Opcode::Constant, Type::i64Type(),
        {Constant{Type::i64Type(), std::int64_t{7}}});
    builder.emit(Opcode::Return, {ValueRef{builtValue.id}});
    (void)entryId;
    Module built = std::move(builder).finish();
    assert(verify(built, errors));

    bool rejectedExhaustedParameterId = false;
    try {
        Builder exhausted("exhausted_ids");
        exhausted.addFunction("main", Type::voidType(),
            {Value{std::numeric_limits<ValueId>::max(), Type::i64Type(), "last"}});
    } catch (const std::overflow_error&) {
        rejectedExhaustedParameterId = true;
    }
    assert(rejectedExhaustedParameterId);

    Module invalid = module;
    invalid.functions[0].blocks[0].instructions.back().operands[0] = ValueRef{99};
    assert(!verify(invalid, errors));
    assert(!errors.empty());

    invalid = module;
    invalid.functions[0].blocks[0].instructions.pop_back();
    assert(!verify(invalid, errors));

    invalid = module;
    Instruction addBeforeDefinition;
    addBeforeDefinition.opcode = Opcode::Add;
    addBeforeDefinition.result = Value{10, Type::i64Type(), "sum"};
    addBeforeDefinition.operands = {ValueRef{11}, ValueRef{12}};
    invalid.functions[0].blocks[0].instructions.insert(
        invalid.functions[0].blocks[0].instructions.begin(), addBeforeDefinition);
    Instruction laterOne;
    laterOne.opcode = Opcode::Constant;
    laterOne.result = Value{11, Type::i64Type(), "one"};
    laterOne.operands.emplace_back(Constant{Type::i64Type(), std::int64_t{1}});
    invalid.functions[0].blocks[0].instructions.insert(
        invalid.functions[0].blocks[0].instructions.begin() + 1, laterOne);
    Instruction laterTwo = laterOne;
    laterTwo.result = Value{12, Type::i64Type(), "two"};
    invalid.functions[0].blocks[0].instructions.insert(
        invalid.functions[0].blocks[0].instructions.begin() + 2, laterTwo);
    assert(!verify(invalid, errors));

    invalid = module;
    invalid.functions[0].blocks[0].instructions[0].operands[0] = Constant{Type::i64Type(), true};
    assert(!verify(invalid, errors));

    invalid = module;
    invalid.functions[0].blocks[0].instructions.back().opcode = Opcode::ConditionalBranch;
    invalid.functions[0].blocks[0].instructions.back().operands.clear();
    invalid.functions[0].blocks[0].instructions.back().targets = {0, 0};
    assert(!verify(invalid, errors));

    invalid = module;
    invalid.functions[0].blocks[0].instructions.back().opcode = Opcode::Branch;
    invalid.functions[0].blocks[0].instructions.back().operands.clear();
    invalid.functions[0].blocks[0].instructions.back().targets = {77};
    assert(!verify(invalid, errors));

    // A definition in the entry block dominates both branches and their merge.
    Module dominating;
    Function dominatingFunction;
    dominatingFunction.name = "dominating_value";
    dominatingFunction.returnType = Type::i64Type();
    dominatingFunction.parameters.push_back(Value{0, Type::boolType(), "condition"});
    BasicBlock dominatingEntry{0, "entry", {}};
    Instruction entryConstant;
    entryConstant.opcode = Opcode::Constant;
    entryConstant.result = Value{1, Type::i64Type(), "base"};
    entryConstant.operands.emplace_back(Constant{Type::i64Type(), std::int64_t{10}});
    dominatingEntry.instructions.push_back(entryConstant);
    Instruction choose;
    choose.opcode = Opcode::ConditionalBranch;
    choose.operands.emplace_back(ValueRef{0});
    choose.targets = {1, 2};
    dominatingEntry.instructions.push_back(choose);
    BasicBlock left{1, "left", {}};
    left.instructions.push_back(Instruction{Opcode::Branch, std::nullopt, {}, {3}, {}, {}});
    BasicBlock right{2, "right", {}};
    right.instructions.push_back(Instruction{Opcode::Branch, std::nullopt, {}, {3}, {}, {}});
    BasicBlock merge{3, "merge", {}};
    Instruction mergedAdd;
    mergedAdd.opcode = Opcode::Add;
    mergedAdd.result = Value{2, Type::i64Type(), "result"};
    mergedAdd.operands = {ValueRef{1}, Constant{Type::i64Type(), std::int64_t{5}}};
    merge.instructions.push_back(mergedAdd);
    Instruction mergedReturn;
    mergedReturn.opcode = Opcode::Return;
    mergedReturn.operands.emplace_back(ValueRef{2});
    merge.instructions.push_back(mergedReturn);
    dominatingFunction.blocks = {dominatingEntry, left, right, merge};
    dominating.functions.push_back(dominatingFunction);
    assert(verify(dominating, errors));

    // A value created on only one branch cannot be read after the merge.
    Module nonDominating = dominating;
    auto& nonDominatingBlocks = nonDominating.functions[0].blocks;
    nonDominatingBlocks[0].instructions.erase(nonDominatingBlocks[0].instructions.begin());
    Instruction branchConstant;
    branchConstant.opcode = Opcode::Constant;
    branchConstant.result = Value{1, Type::i64Type(), "branch_only"};
    branchConstant.operands.emplace_back(Constant{Type::i64Type(), std::int64_t{10}});
    nonDominatingBlocks[1].instructions.insert(nonDominatingBlocks[1].instructions.begin(), branchConstant);
    assert(!verify(nonDominating, errors));

    // A const opcode must carry a literal, not a reference to another value.
    Module nonLiteralConstant = module;
    nonLiteralConstant.functions[0].blocks[0].instructions[0].operands[0] = ValueRef{0};
    assert(!verify(nonLiteralConstant, errors));

    // Ordinary instructions cannot carry control-flow targets.
    Module strayTarget = module;
    strayTarget.functions[0].blocks[0].instructions[0].targets = {0};
    assert(!verify(strayTarget, errors));


    // Calls are checked against module-wide function signatures.
    Module calls;
    Function callee;
    callee.name = "identity";
    callee.returnType = Type::i64Type();
    callee.parameters.push_back(Value{0, Type::i64Type(), "value"});
    BasicBlock calleeEntry{0, "entry", {}};
    Instruction calleeReturn;
    calleeReturn.opcode = Opcode::Return;
    calleeReturn.operands.emplace_back(ValueRef{0});
    calleeEntry.instructions.push_back(calleeReturn);
    callee.blocks.push_back(calleeEntry);
    Function caller;
    caller.name = "caller";
    caller.returnType = Type::i64Type();
    caller.parameters.push_back(Value{0, Type::boolType(), "wrong_type"});
    BasicBlock callerEntry{0, "entry", {}};
    Instruction badCall;
    badCall.opcode = Opcode::Call;
    badCall.result = Value{1, Type::i64Type(), "result"};
    badCall.operands.emplace_back(ValueRef{0});
    badCall.symbol = "identity";
    callerEntry.instructions.push_back(badCall);
    Instruction callerReturn;
    callerReturn.opcode = Opcode::Return;
    callerReturn.operands.emplace_back(ValueRef{1});
    callerEntry.instructions.push_back(callerReturn);
    caller.blocks.push_back(callerEntry);
    calls.functions = {callee, caller};
    assert(!verify(calls, errors));

    // Pointer-backed storage operations must preserve their element type.
    Module badStorage;
    Function storageFunction;
    storageFunction.name = "bad_storage";
    storageFunction.returnType = Type::voidType();
    BasicBlock storageEntry{0, "entry", {}};
    Instruction slot;
    slot.opcode = Opcode::Alloca;
    slot.result = Value{0, Type::named(TypeKind::Pointer, "i64"), "slot"};
    storageEntry.instructions.push_back(slot);
    Instruction wrongStore;
    wrongStore.opcode = Opcode::Store;
    wrongStore.operands = {ValueRef{0}, Constant{Type::boolType(), true}};
    storageEntry.instructions.push_back(wrongStore);
    Instruction storageReturn;
    storageReturn.opcode = Opcode::Return;
    storageEntry.instructions.push_back(storageReturn);
    storageFunction.blocks.push_back(storageEntry);
    badStorage.functions.push_back(storageFunction);
    assert(!verify(badStorage, errors));

    // Named aggregate types must resolve against module type declarations.
    Module unknownParameterType;
    Function unknownParameterFunction;
    unknownParameterFunction.name = "unknown_parameter_type";
    unknownParameterFunction.returnType = Type::voidType();
    unknownParameterFunction.parameters.push_back(
        Value{0, Type::named(TypeKind::Struct, "MissingStruct"), "value"});
    unknownParameterFunction.blocks.push_back(BasicBlock{0, "entry", {
        Instruction{Opcode::Return, std::nullopt, {}, {}, {}, {}}
    }});
    unknownParameterType.functions.push_back(unknownParameterFunction);
    assert(!verify(unknownParameterType, errors));

    Module unknownNestedArrayType;
    Function unknownArrayFunction;
    unknownArrayFunction.name = "unknown_nested_array_type";
    unknownArrayFunction.returnType = Type::voidType();
    unknownArrayFunction.parameters.push_back(
        Value{0, Type::arrayType("array<struct<MissingNested>>"), "items"});
    unknownArrayFunction.blocks.push_back(BasicBlock{0, "entry", {
        Instruction{Opcode::Return, std::nullopt, {}, {}, {}, {}}
    }});
    unknownNestedArrayType.functions.push_back(unknownArrayFunction);
    assert(!verify(unknownNestedArrayType, errors));

    Module unknownFieldType;
    unknownFieldType.structTypes.push_back(StructDefinition{
        "Container", {{"item", Type::named(TypeKind::Enum, "MissingEnum")}}
    });
    Function unknownFieldFunction;
    unknownFieldFunction.name = "main";
    unknownFieldFunction.returnType = Type::voidType();
    unknownFieldFunction.blocks.push_back(BasicBlock{0, "entry", {
        Instruction{Opcode::Return, std::nullopt, {}, {}, {}, {}}
    }});
    unknownFieldType.functions.push_back(unknownFieldFunction);
    assert(!verify(unknownFieldType, errors));

    // Forward references between declared aggregate types remain valid.
    Module forwardTypes;
    forwardTypes.structTypes.push_back(StructDefinition{
        "Outer", {{"inner", Type::named(TypeKind::Struct, "Inner")}}
    });
    forwardTypes.structTypes.push_back(StructDefinition{
        "Inner", {{"value", Type::i64Type()}}
    });
    forwardTypes.enumTypes.push_back(EnumDefinition{"Mode", {"Off", "On"}});
    Function forwardTypeFunction;
    forwardTypeFunction.name = "accept";
    forwardTypeFunction.returnType = Type::voidType();
    forwardTypeFunction.parameters.push_back(Value{0, Type::named(TypeKind::Struct, "Outer"), "outer"});
    forwardTypeFunction.parameters.push_back(Value{1, Type::arrayType("array<enum<Mode>>"), "nestedModes"});
    forwardTypeFunction.parameters.push_back(Value{2, Type::named(TypeKind::Pointer, "struct<Inner>"), "innerPointer"});
    forwardTypeFunction.blocks.push_back(BasicBlock{0, "entry", {
        Instruction{Opcode::Return, std::nullopt, {}, {}, {}, {}}
    }});
    forwardTypes.functions.push_back(forwardTypeFunction);
    assert(verify(forwardTypes, errors));

    Builder pb("phi_smoke"); pb.addFunction("choose",Type::i64Type(),{Value{0,Type::boolType(),"condition"}});
    auto pe=pb.addBlock("entry"), pl=pb.addBlock("left"), pr=pb.addBlock("right"), pm=pb.addBlock("merge");
    pb.setInsertPoint(pe); pb.emit(Opcode::ConditionalBranch,{ValueRef{0}},{pl,pr});
    pb.setInsertPoint(pl); auto lv=pb.emitValue(Opcode::Constant,Type::i64Type(),{Constant{Type::i64Type(),std::int64_t{10}}}); pb.emit(Opcode::Branch,{},{pm});
    pb.setInsertPoint(pr); auto rv=pb.emitValue(Opcode::Constant,Type::i64Type(),{Constant{Type::i64Type(),std::int64_t{20}}}); pb.emit(Opcode::Branch,{},{pm});
    pb.setInsertPoint(pm); auto selected=pb.emitPhi(Type::i64Type(),{PhiIncoming{pl,ValueRef{lv.id}},PhiIncoming{pr,ValueRef{rv.id}}},"selected"); pb.emit(Opcode::Return,{ValueRef{selected.id}});
    Module phi=std::move(pb).finish(); assert(verify(phi,errors));
    Module badPhi=phi; badPhi.functions[0].blocks.back().instructions.front().incoming.pop_back(); assert(!verify(badPhi,errors));

    Module ext; ext.externalFunctions.push_back({"og_window.create",Type::i64Type(),{Type::i64Type(),Type::i64Type()},"c"});
    Builder eb("external"); eb.addFunction("main",Type::i64Type()); eb.addBlock("entry"); auto er=eb.emitValue(Opcode::ExternalCall,Type::i64Type(),{Constant{Type::i64Type(),std::int64_t{800}},Constant{Type::i64Type(),std::int64_t{600}}},"og_window.create"); eb.emit(Opcode::Return,{ValueRef{er.id}}); ext.functions=std::move(eb).finish().functions; assert(verify(ext,errors));

    return 0;
}
