#include "orbit/ir/interpreter.hpp"
#include "orbit/ir/graphics_device.hpp"

#include <cassert>
#include <cstdint>
#include <sstream>
#include <string>

using namespace orbit::ir;

class MockGraphics final : public GraphicsDevice {
public:
    int creates{0};
    int polls{0};
    int closes{0};
    int cubes3d{0};
    std::int64_t createWindow(const std::string&,int,int,std::string&) override { ++creates; return 41; }
    bool clear(std::int64_t,int,int,int,std::string&) override { return true; }
    bool rectangle(std::int64_t,int,int,int,int,int,int,int,std::string&) override { return true; }
    bool text(std::int64_t,int,int,const std::string&,int,int,int,std::string&) override { return true; }
    bool present(std::int64_t,std::string&) override { return true; }
    bool setTitle(std::int64_t,const std::string&,std::string&) override { return true; }
    bool setSize(std::int64_t,int,int,std::string&) override { return true; }
    bool poll(std::int64_t,bool& open,std::string&) override { ++polls; open=true; return true; }
    bool keyDown(std::int64_t,const std::string&,bool& down,std::string&) override { down=false; return true; }
    bool keyPressed(std::int64_t,const std::string&,bool& pressed,std::string&) override { pressed=false; return true; }
    bool mousePosition(std::int64_t,int& x,int& y,std::string&) override { x=12; y=34; return true; }
    bool mouseDown(std::int64_t,int,bool& down,std::string&) override { down=false; return true; }
    bool mousePressed(std::int64_t,int,bool& pressed,std::string&) override { pressed=false; return true; }
    bool takeTextInput(std::int64_t,std::string& text,std::string&) override { text=""; return true; }
    bool close(std::int64_t,std::string&) override { ++closes; return true; }
    bool setCamera3D(std::int64_t,double,double,double,double,double,double,std::string&) override { return true; }
    bool line3D(std::int64_t,double,double,double,double,double,double,int,int,int,std::string&) override { return true; }
    bool cube3D(std::int64_t,double,double,double,double,int,int,int,std::string&) override { ++cubes3d; return true; }
    bool triangle3D(std::int64_t,double,double,double,double,double,double,double,double,double,int,int,int,std::string&) override { return true; }
    bool solidCube3D(std::int64_t,double,double,double,double,int,int,int,std::string&) override { return true; }
    bool setRenderDistance3D(std::int64_t,double,std::string&) override { return true; }
    bool setWireframe3D(std::int64_t,bool,std::string&) override { return true; }
    bool setVsync3D(std::int64_t,bool,std::string&) override { return true; }
    bool setFpsLimit3D(std::int64_t,int,std::string&) override { return true; }
    void delay(int) override {}
};

static RuntimeValue run(Module module) {
    std::ostringstream output;
    ExecutionOptions options; options.output = &output;
    Interpreter interpreter(options);
    auto result = interpreter.run(module);
    if (!result.success) {
        assert(false && "IR runtime execution failed");
    }
    return result.value;
}

static Module arithmeticModule() {
    Module m; m.name = "arithmetic";
    Function f; f.name = "main"; f.returnType = Type::i64Type();
    BasicBlock b{0, "entry", {}};
    b.instructions.push_back({Opcode::Constant, Value{0,Type::i64Type(),"a"}, {Constant{Type::i64Type(),std::int64_t{20}}}});
    b.instructions.push_back({Opcode::Constant, Value{1,Type::i64Type(),"b"}, {Constant{Type::i64Type(),std::int64_t{22}}}});
    b.instructions.push_back({Opcode::Add, Value{2,Type::i64Type(),"sum"}, {ValueRef{0},ValueRef{1}}});
    b.instructions.push_back({Opcode::Return, std::nullopt, {ValueRef{2}}});
    f.blocks.push_back(std::move(b)); m.functions.push_back(std::move(f)); return m;
}

static Module phiModule() {
    Module m; m.name="phi";
    Function f; f.name="main"; f.returnType=Type::i64Type();
    BasicBlock entry{0,"entry",{}};
    entry.instructions.push_back({Opcode::Constant,Value{0,Type::boolType(),"condition"},{Constant{Type::boolType(),true}}});
    entry.instructions.push_back({Opcode::ConditionalBranch,std::nullopt,{ValueRef{0}},{1,2}});
    BasicBlock left{1,"left",{}};
    left.instructions.push_back({Opcode::Constant,Value{1,Type::i64Type(),"left_value"},{Constant{Type::i64Type(),std::int64_t{7}}}});
    left.instructions.push_back({Opcode::Branch,std::nullopt,{}, {3}});
    BasicBlock right{2,"right",{}};
    right.instructions.push_back({Opcode::Constant,Value{2,Type::i64Type(),"right_value"},{Constant{Type::i64Type(),std::int64_t{9}}}});
    right.instructions.push_back({Opcode::Branch,std::nullopt,{}, {3}});
    BasicBlock merge{3,"merge",{}};
    Instruction phi; phi.opcode=Opcode::Phi; phi.result=Value{3,Type::i64Type(),"selected"};
    phi.incoming={{1,ValueRef{1}},{2,ValueRef{2}}}; merge.instructions.push_back(phi);
    merge.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{3}}});
    f.blocks={entry,left,right,merge};m.functions.push_back(f);return m;
}

static Module arrayModule() {
    Module m; m.name="array";
    Function f;f.name="main";f.returnType=Type::i64Type();
    BasicBlock b{0,"entry",{}};
    b.instructions.push_back({Opcode::Constant,Value{0,Type::i64Type(),"first"},{Constant{Type::i64Type(),std::int64_t{12}}}});
    b.instructions.push_back({Opcode::Constant,Value{1,Type::i64Type(),"second"},{Constant{Type::i64Type(),std::int64_t{34}}}});
    b.instructions.push_back({Opcode::ArrayCreate,Value{2,Type::arrayType("i64"),"items"},{ValueRef{0},ValueRef{1}}});
    b.instructions.push_back({Opcode::Constant,Value{3,Type::i64Type(),"index"},{Constant{Type::i64Type(),std::int64_t{1}}}});
    b.instructions.push_back({Opcode::ArrayGet,Value{4,Type::i64Type(),"item"},{ValueRef{2},ValueRef{3}}});
    b.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{4}}});
    f.blocks.push_back(b);m.functions.push_back(f);return m;
}

static Module callModule() {
    Module m;m.name="call";
    Function twice;twice.name="twice";twice.returnType=Type::i64Type();twice.parameters={{0,Type::i64Type(),"x"}};
    BasicBlock tb{0,"entry",{}};
    tb.instructions.push_back({Opcode::Add,Value{1,Type::i64Type(),"twice"},{ValueRef{0},ValueRef{0}}});
    tb.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{1}}});twice.blocks.push_back(tb);
    Function main;main.name="main";main.returnType=Type::i64Type();BasicBlock mb{0,"entry",{}};
    mb.instructions.push_back({Opcode::Constant,Value{0,Type::i64Type(),"input"},{Constant{Type::i64Type(),std::int64_t{21}}}});
    Instruction call;call.opcode=Opcode::Call;call.result=Value{1,Type::i64Type(),"result"};call.operands={ValueRef{0}};call.symbol="twice";mb.instructions.push_back(call);
    mb.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{1}}});main.blocks.push_back(mb);m.functions={twice,main};return m;
}

static Module memoryModule() {
    Module m;m.name="memory";Function f;f.name="main";f.returnType=Type::i64Type();BasicBlock b{0,"entry",{}};
    b.instructions.push_back({Opcode::Alloca,Value{0,Type::named(TypeKind::Pointer,"i64"),"slot"},{}});
    b.instructions.push_back({Opcode::Constant,Value{1,Type::i64Type(),"value"},{Constant{Type::i64Type(),std::int64_t{55}}}});
    b.instructions.push_back({Opcode::Store,std::nullopt,{ValueRef{0},ValueRef{1}}});
    b.instructions.push_back({Opcode::Load,Value{2,Type::i64Type(),"loaded"},{ValueRef{0}}});
    b.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{2}}});f.blocks.push_back(b);m.functions.push_back(f);return m;
}

int main() {
    std::vector<VerificationError> errors;
    auto arithmetic=arithmeticModule();assert(verify(arithmetic,errors));
    auto result=run(arithmetic);assert(std::get<std::int64_t>(result.payload)==42);
    auto phi=phiModule();assert(verify(phi,errors));
    result=run(phi);assert(std::get<std::int64_t>(result.payload)==7);
    auto array=arrayModule();assert(verify(array,errors));
    result=run(array);assert(std::get<std::int64_t>(result.payload)==34);
    auto call=callModule();assert(verify(call,errors));
    result=run(call);assert(std::get<std::int64_t>(result.payload)==42);
    auto memory=memoryModule();assert(verify(memory,errors));
    result=run(memory);assert(std::get<std::int64_t>(result.payload)==55);

    // Typed external calls execute only through an explicitly registered host callback.
    {
        Module external;external.name="external-registry";external.externalFunctions.push_back({"host_twice",Type::i64Type(),{Type::i64Type()},"c"});
        Function f;f.name="main";f.returnType=Type::i64Type();BasicBlock b{0,"entry",{}};
        b.instructions.push_back({Opcode::Constant,Value{0,Type::i64Type(),"input"},{Constant{Type::i64Type(),std::int64_t{21}}}});
        Instruction call;call.opcode=Opcode::ExternalCall;call.result=Value{1,Type::i64Type(),"external_result"};call.operands={ValueRef{0}};call.symbol="host_twice";b.instructions.push_back(call);
        b.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{1}}});f.blocks.push_back(b);external.functions.push_back(f);
        std::vector<VerificationError> externalErrors;assert(verify(external,externalErrors));
        ExecutionOptions options;options.externalFunctions["host_twice"]=[](const std::vector<RuntimeValue>& args,std::string&){return RuntimeValue{Type::i64Type(),std::get<std::int64_t>(args.at(0).payload)*2};};
        Interpreter externalInterpreter(options);auto externalResult=externalInterpreter.run(external);assert(externalResult.success&&std::get<std::int64_t>(externalResult.value.payload)==42);
    }

    // REV9.1 runtime parity: string helpers and array join execute in independent IR.
    {
        Module parity; parity.name="rev9-runtime-parity";
        Function f; f.name="main"; f.returnType=Type::i64Type();
        BasicBlock b{0,"entry",{}};
        b.instructions.push_back({Opcode::Constant,Value{0,Type::stringType(),"padded"},{Constant{Type::stringType(),std::string("  ORBIT  ")}}});
        Instruction trim; trim.opcode=Opcode::IntrinsicCall; trim.result=Value{1,Type::stringType(),"trimmed"}; trim.operands={ValueRef{0}}; trim.symbol="trim"; b.instructions.push_back(trim);
        Instruction length; length.opcode=Opcode::IntrinsicCall; length.result=Value{2,Type::i64Type(),"trimmed_length"}; length.operands={ValueRef{1}}; length.symbol="len"; b.instructions.push_back(length);
        b.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{2}}});
        f.blocks.push_back(b); parity.functions.push_back(f);
        std::vector<VerificationError> parityErrors; assert(verify(parity,parityErrors));
        result=run(parity); assert(std::get<std::int64_t>(result.payload)==5);
    }
    {
        Module parity; parity.name="rev9-array-join";
        Function f; f.name="main"; f.returnType=Type::i64Type(); BasicBlock b{0,"entry",{}};
        b.instructions.push_back({Opcode::Constant,Value{0,Type::stringType(),"a"},{Constant{Type::stringType(),std::string("A")}}});
        b.instructions.push_back({Opcode::Constant,Value{1,Type::stringType(),"b"},{Constant{Type::stringType(),std::string("B")}}});
        b.instructions.push_back({Opcode::ArrayCreate,Value{2,Type::arrayType("string"),"items"},{ValueRef{0},ValueRef{1}}});
        b.instructions.push_back({Opcode::Constant,Value{3,Type::stringType(),"separator"},{Constant{Type::stringType(),std::string(";")}}});
        Instruction join; join.opcode=Opcode::IntrinsicCall; join.result=Value{4,Type::stringType(),"joined"}; join.operands={ValueRef{2},ValueRef{3}}; join.symbol="join"; b.instructions.push_back(join);
        Instruction length; length.opcode=Opcode::IntrinsicCall; length.result=Value{5,Type::i64Type(),"joined_length"}; length.operands={ValueRef{4}}; length.symbol="len"; b.instructions.push_back(length);
        b.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{5}}}); f.blocks.push_back(b); parity.functions.push_back(f);
        std::vector<VerificationError> parityErrors; assert(verify(parity,parityErrors));
        result=run(parity); assert(std::get<std::int64_t>(result.payload)==3);
    }

    // Native graphics instructions call the typed graphics backend directly.
    {
        Module graphics; graphics.name="native-graphics";
        Function f; f.name="main"; f.returnType=Type::boolType();
        BasicBlock b{0,"entry",{}};
        b.instructions.push_back({Opcode::Constant,Value{0,Type::stringType(),"title"},{Constant{Type::stringType(),std::string("test")}}});
        b.instructions.push_back({Opcode::Constant,Value{1,Type::i64Type(),"width"},{Constant{Type::i64Type(),std::int64_t{320}}}});
        b.instructions.push_back({Opcode::Constant,Value{2,Type::i64Type(),"height"},{Constant{Type::i64Type(),std::int64_t{240}}}});
        b.instructions.push_back({Opcode::GraphicsWindowCreate,Value{3,Type::i64Type(),"window"},{ValueRef{0},ValueRef{1},ValueRef{2}}});
        b.instructions.push_back({Opcode::GraphicsWindowPoll,Value{4,Type::boolType(),"open"},{ValueRef{3}}});
        b.instructions.push_back({Opcode::Graphics3DCube,Value{5,Type::i64Type(),"cube"},{
            ValueRef{3},Constant{Type::f64Type(),0.0},Constant{Type::i64Type(),std::int64_t{0}},
            Constant{Type::f64Type(),6.0},Constant{Type::i64Type(),std::int64_t{2}},
            Constant{Type::i64Type(),std::int64_t{80}},Constant{Type::i64Type(),std::int64_t{170}},
            Constant{Type::i64Type(),std::int64_t{255}}}});
        b.instructions.push_back({Opcode::GraphicsWindowClose,Value{6,Type::i64Type(),"closed"},{ValueRef{3}}});
        b.instructions.push_back({Opcode::Return,std::nullopt,{ValueRef{4}}});
        f.blocks.push_back(std::move(b)); graphics.functions.push_back(std::move(f));
        MockGraphics device; ExecutionOptions options; options.graphics=&device;
        Interpreter nativeInterpreter(options); const auto nativeResult=nativeInterpreter.run(graphics);
        assert(nativeResult.success && std::get<bool>(nativeResult.value.payload));
        assert(device.creates==1 && device.polls==1 && device.closes==1 && device.cubes3d==1);
    }

    // REV9.4.2: opt-in profiling records per-opcode and per-function execution data.
    {
        ExecutionOptions profileOptions;
        profileOptions.collectProfile = true;
        Interpreter profileInterpreter(profileOptions);
        const auto profiled = profileInterpreter.run(callModule());
        assert(profiled.success);
        assert(profiled.instructionsExecuted == 5);
        assert(profiled.elapsedNanoseconds > 0);
        assert(profiled.opcodeCounts.size() == static_cast<std::size_t>(Opcode::Return) + 1);
        assert(profiled.opcodeCounts[static_cast<std::size_t>(Opcode::Constant)] == 1);
        assert(profiled.opcodeCounts[static_cast<std::size_t>(Opcode::Add)] == 1);
        assert(profiled.opcodeCounts[static_cast<std::size_t>(Opcode::Call)] == 1);
        assert(profiled.opcodeCounts[static_cast<std::size_t>(Opcode::Return)] == 2);
        assert(profiled.functionProfiles.size() == 2);
        for (const auto& function : profiled.functionProfiles) {
            assert(function.calls == 1);
            assert(function.instructions > 0);
            assert(function.inclusiveNanoseconds > 0);
        }
    }

    // REV9.4: instruction-budget failures report the configured limit and executed count.
    {
        ExecutionOptions limitedOptions;
        limitedOptions.maxInstructions = 2;
        limitedOptions.collectProfile = true;
        Interpreter limitedInterpreter(limitedOptions);
        const auto limited = limitedInterpreter.run(arithmeticModule());
        assert(!limited.success);
        assert(limited.instructionsExecuted == 3);
        assert(limited.error.find("limit: 2") != std::string::npos);
        assert(limited.error.find("executed: 3") != std::string::npos);
        assert(limited.opcodeCounts[static_cast<std::size_t>(Opcode::Constant)] == 2);
        assert(limited.functionProfiles.size() == 1);
    }

    // Runtime faults are reported as structured failures rather than escaping exceptions.
    auto bad=arrayModule();
    bad.functions[0].blocks[0].instructions[3].operands[0]=Constant{Type::i64Type(),std::int64_t{8}};
    Interpreter interpreter;
    auto failure=interpreter.run(bad);
    assert(!failure.success && failure.error.find("out of bounds")!=std::string::npos);
}
