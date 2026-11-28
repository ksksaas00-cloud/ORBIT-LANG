#include "orbit/ast.hpp"
#include "orbit/diagnostic.hpp"
#include "orbit/ir/ir.hpp"
#include "orbit/ir/lowering.hpp"
#include "orbit/ir/optimizer.hpp"
#include "orbit/lexer.hpp"
#include "orbit/parser.hpp"
#include "orbit/semantic.hpp"

#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>


#ifndef ORBIT_SOURCE_DIR
#define ORBIT_SOURCE_DIR "."
#endif

namespace {
struct ParsedProgram {
    orbit::DiagnosticEngine diagnostics;
    std::vector<orbit::Token> tokens;
    orbit::AstNode ast;
};

ParsedProgram parseProgram(const std::string& source) {
    ParsedProgram parsed;
    orbit::Lexer lexer(source, parsed.diagnostics, "rev13_lowering_test.orb");
    parsed.tokens = lexer.scanTokens();
    orbit::Parser parser(parsed.tokens, parsed.diagnostics);
    assert(parser.parse());
    orbit::SemanticAnalyzer semantic(parsed.tokens, parsed.diagnostics);
    if (!semantic.analyze()) { parsed.diagnostics.print(std::cerr, "lowering-test"); assert(false); }
    orbit::AstBuilder astBuilder(parsed.tokens);
    parsed.ast = astBuilder.build();
    return parsed;
}
}

int main() {
    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " let window: int = og_window.create(\"IR graphics\", 640, 480);"
            " while (og_window.poll(window)) {"
            "   og_window.clear(window, 12, 18, 32);"
            "   og_window.rect(window, 10, 20, 100, 80, 255, 100, 40);"
            "   if (og_input.key_down(window, \"SPACE\")) { og3d.cube(window, 0, 0, 6, 2, 80, 170, 255); }"
            "   og_window.present(window);"
            "   og_window.delay(16);"
            " }"
            " og_window.close(window);"
            " return 0;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "native_graphics_lowering"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool create=false, poll=false, clear=false, rect=false, present=false, close=false;
        bool inputKey=false, cube3d=false;
        for(const auto& block:module.functions.front().blocks) for(const auto& instruction:block.instructions) {
            create |= instruction.opcode==orbit::ir::Opcode::GraphicsWindowCreate;
            poll |= instruction.opcode==orbit::ir::Opcode::GraphicsWindowPoll;
            clear |= instruction.opcode==orbit::ir::Opcode::GraphicsWindowClear;
            rect |= instruction.opcode==orbit::ir::Opcode::GraphicsWindowRect;
            present |= instruction.opcode==orbit::ir::Opcode::GraphicsWindowPresent;
            close |= instruction.opcode==orbit::ir::Opcode::GraphicsWindowClose;
            inputKey |= instruction.opcode==orbit::ir::Opcode::GraphicsInputKeyDown;
            cube3d |= instruction.opcode==orbit::ir::Opcode::Graphics3DCube;
        }
        assert(create && poll && clear && rect && present && close && inputKey && cube3d);
    }

    {
        std::ifstream example(std::string(ORBIT_SOURCE_DIR) + "/examples/ir_control_flow_rev13.orb");
        assert(example.good());
        std::ostringstream source;
        source << example.rdbuf();
        auto parsed = parseProgram(source.str());
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "rev13_control_flow_example"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn calculate(a: int, b: int) -> int {"
            " let doubled: int = (a + b) * 2;"
            " let answer = doubled - 3;"
            " return answer;"
            "}"
            "fn main() -> int { return 42; }");

        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "rev13_smoke"));
        assert(!parsed.diagnostics.hasErrors());
        assert(module.name == "rev13_smoke");
        assert(module.functions.size() == 2);
        assert(module.functions[0].name == "calculate");
        assert(module.functions[0].parameters.size() == 2);
        assert(module.functions[0].returnType == orbit::ir::Type::i64Type());

        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        std::ostringstream dump;
        orbit::ir::dump(module, dump);
        assert(dump.str().find("func @calculate") != std::string::npos);
        assert(dump.str().find("mul") != std::string::npos);
        assert(dump.str().find("ret") != std::string::npos);
    }

    {
        auto parsed = parseProgram("fn main() -> int { loop { return 1; } }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "infinite_loop_return"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        assert(module.functions[0].blocks.size() == 3);
    }

    {
        auto parsed = parseProgram(
            "fn scan(flag: bool) -> int {"
            " loop { if (flag) { break; } else { continue; } }"
            " return 5;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "loop_break_continue"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasBackEdge = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions)
                if (instruction.opcode == orbit::ir::Opcode::Branch && !instruction.targets.empty() &&
                    instruction.targets[0] == 1) hasBackEdge = true;
        assert(hasBackEdge);
    }

    {
        auto parsed = parseProgram(
            "fn stop(flag: bool) -> int {"
            " while (flag) { if (flag) { break; } continue; }"
            " return 0;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "while_break_continue"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn sumTo(limit: int) -> int {"
            " var total: int = 0;"
            " for (var i: int = 0; i < limit; i += 1) { total += i; }"
            " return total;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "c_style_for"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasForCondition = false, hasIncrement = false;
        for (const auto& block : module.functions[0].blocks) {
            hasForCondition |= block.name == "for.cond";
            hasIncrement |= block.name == "for.inc";
        }
        assert(hasForCondition && hasIncrement);
    }

    {
        auto parsed = parseProgram(
            "fn classify(value: int) -> int {"
            " match (value) {"
            " 1 => { return 10; },"
            " -2 => { return 20; },"
            " _ => { return 30; }"
            " }"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "integer_match"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasComparison = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions)
                hasComparison |= instruction.opcode == orbit::ir::Opcode::Equal;
        assert(hasComparison);
    }

    {
        auto parsed = parseProgram(
            "fn classify(value: string) -> int {"
            " match (value) { \"orbit\" => { return 1; }, _ => { return 0; } }"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "string_match"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn sumTo(limit: int) -> int {"
            " var total: int = 0;"
            " for (var i: int = 0; i < limit; i += 1) { total += i; }"
            " return total;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "c_style_for"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasForCondition = false, hasIncrement = false;
        for (const auto& block : module.functions[0].blocks) {
            hasForCondition |= block.name == "for.cond";
            hasIncrement |= block.name == "for.inc";
        }
        assert(hasForCondition && hasIncrement);
    }

    {
        std::ifstream example(std::string(ORBIT_SOURCE_DIR) + "/examples/arrays_for_in_ir_rev14_1.orb");
        assert(example.good());
        std::ostringstream source;
        source << example.rdbuf();
        auto parsed = parseProgram(source.str());
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "arrays_for_in_rev14_1_example"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " let values: array = [10, 20, 30];"
            " var total: int = 0;"
            " for (value in values) { total += value; }"
            " return total + len(values);"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        if (!lowering.lower(parsed.ast, module, "array_for_in")) { parsed.diagnostics.print(std::cerr, "lowering-test"); assert(false); }
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasArrayCreate = false, hasArrayGet = false, hasLength = false, hasForIn = false;
        for (const auto& block : module.functions[0].blocks) {
            hasForIn |= block.name == "forin.cond";
            for (const auto& instruction : block.instructions) {
                hasArrayCreate |= instruction.opcode == orbit::ir::Opcode::ArrayCreate;
                hasArrayGet |= instruction.opcode == orbit::ir::Opcode::ArrayGet;
                hasLength |= instruction.opcode == orbit::ir::Opcode::Length;
            }
        }
        assert(hasArrayCreate && hasArrayGet && hasLength && hasForIn);
    }

    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " let values: array = [1, 2, 3, 4];"
            " var total: int = 0;"
            " for (value in values) { if (value == 2) { continue; } if (value == 4) { break; } total += value; }"
            " return total;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "array_for_in_control"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " var values: array = [4, 5, 6];"
            " values[1] = 42;"
            " return values[1];"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "array_index_set"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasArrayGet = false, hasArraySet = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions) {
                hasArrayGet |= instruction.opcode == orbit::ir::Opcode::ArrayGet;
                hasArraySet |= instruction.opcode == orbit::ir::Opcode::ArraySet;
            }
        assert(hasArrayGet && hasArraySet);
    }

    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " var values: array = [4, 5, 6];"
            " set(values, 1, 42);"
            " return values[1];"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "array_set_builtin"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool hasArraySet = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions)
                hasArraySet |= instruction.opcode == orbit::ir::Opcode::ArraySet;
        assert(hasArraySet);
    }

    {
        auto parsed = parseProgram(
            "fn count_items(values: array) -> int { return len(values); }"
            "fn main() -> int { let values: array = [4, 5, 6]; return count_items(values); }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "array_parameter"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn main() -> int { let values: array = [4, 5]; return len(values); }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "array_length"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " let matrix: array = [[1, 2], [3, 4]];"
            " return len(matrix);"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "nested_arrays"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram("fn invalid() -> int { break; return 0; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(!lowering.lower(parsed.ast, module, "break_outside_loop"));
        assert(module.functions.empty());
        assert(parsed.diagnostics.hasErrors());
    }

    {
        auto parsed = parseProgram("fn main() -> int { let x: int = 1; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(!lowering.lower(parsed.ast, module, "missing_return"));
        assert(module.functions.empty());
        assert(parsed.diagnostics.hasErrors());
    }

    {
        auto parsed = parseProgram(
            "fn scale(x: float) -> float { let result = -x * 2.5; return result; }"
            "fn noop() -> void { return; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "float_and_void"));
        assert(module.functions.size() == 2);
        assert(module.functions[0].returnType == orbit::ir::Type::f64Type());
        assert(module.functions[1].returnType == orbit::ir::Type::voidType());
    }

    {
        auto parsed = parseProgram(
            "fn maybe(flag: bool) -> int {"
            " while (flag) { return 7; }"
            " return 9;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "while_loop"));
        assert(module.functions[0].blocks.size() == 4);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn repeat(flag: bool) -> int {"
            " while (flag) { let temporary: int = 3; }"
            " return 9;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "while_backedge"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        assert(module.functions[0].blocks.size() == 4);
    }

    {
        auto parsed = parseProgram(
            "fn choose(flag: bool) -> int {"
            " if (flag) { return 11; } else { return 22; }"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "if_else_returns"));
        assert(module.functions.size() == 1);
        assert(module.functions[0].blocks.size() == 3);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn choose(flag: bool) -> int {"
            " if (flag) { return 11; }"
            " return 22;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "if_without_else"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        assert(module.functions[0].blocks.size() == 3);
    }

    {
        auto parsed = parseProgram("fn concat(left: string, right: string) -> string { return left + right; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "string_concat"));
        assert(module.functions[0].returnType == orbit::ir::Type::stringType());
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram("fn echo(value: string) -> string { return value; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "string_parameter"));
        assert(module.functions.size() == 1);
        assert(module.functions[0].parameters.size() == 1);
        assert(module.functions[0].parameters[0].type == orbit::ir::Type::stringType());
    }

    {
        auto parsed = parseProgram(
            "fn side() -> bool { return true; }"
            "fn main(flag: bool) -> bool { return flag && side() || false; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "short_circuit_logic"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        bool callInLogicRhs = false;
        for (const auto& block : module.functions[1].blocks) {
            if (block.name.find("logic.rhs") == 0) {
                for (const auto& instruction : block.instructions)
                    callInLogicRhs |= instruction.opcode == orbit::ir::Opcode::Call && instruction.symbol == "side";
            }
        }
        assert(callInLogicRhs);
    }

    {
        auto parsed = parseProgram("fn main() -> bool { return 1 < 2; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "comparison"));
        assert(module.functions.size() == 1);
        assert(module.functions[0].returnType == orbit::ir::Type::boolType());
    }


    {
        // Forward and nested calls are resolved from the module-wide signature table.
        auto parsed = parseProgram(
            "fn main() -> int { return addOne(addOne(40)); }"
            "fn addOne(value: int) -> int { return value + 1; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "forward_nested_calls"));
        assert(module.functions.size() == 2);
        std::size_t callCount = 0;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions)
                if (instruction.opcode == orbit::ir::Opcode::Call) ++callCount;
        assert(callCount == 2);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
        std::ostringstream dump;
        orbit::ir::dump(module, dump);
        assert(dump.str().find("call @addOne") != std::string::npos);
    }

    {
        auto parsed = parseProgram(
            "fn isPositive(value: int) -> bool { return value > 0; }"
            "fn main() -> int { if (isPositive(3)) { return 1; } else { return 0; } }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "call_in_condition"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }


    {
        auto parsed = parseProgram(
            "fn notify(value: int) -> void { return; }"
            "fn main() -> int { notify(7); return 0; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "void_call_statement"));
        bool foundVoidCall = false;
        for (const auto& block : module.functions[1].blocks)
            for (const auto& instruction : block.instructions)
                if (instruction.opcode == orbit::ir::Opcode::Call && instruction.symbol == "notify" &&
                    !instruction.result) foundVoidCall = true;
        assert(foundVoidCall);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }


    {
        auto parsed = parseProgram(
            "fn main() -> int {"
            " var total: int = 1;"
            " total += 4;"
            " total = total * 2;"
            " return total;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "mutable_local_storage"));
        bool hasAlloca = false, hasLoad = false, hasStore = false;
        for (const auto& block : module.functions[0].blocks) {
            for (const auto& instruction : block.instructions) {
                hasAlloca |= instruction.opcode == orbit::ir::Opcode::Alloca;
                hasLoad |= instruction.opcode == orbit::ir::Opcode::Load;
                hasStore |= instruction.opcode == orbit::ir::Opcode::Store;
            }
        }
        assert(hasAlloca && hasLoad && hasStore);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }


    {
        auto parsed = parseProgram(
            "fn main() -> string {"
            " var message: string = \"orbit\";"
            " message += \" lang\";"
            " return message + \"!\";"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "string_literals_and_mutation"));
        std::size_t stringConstants = 0;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions)
                if (instruction.opcode == orbit::ir::Opcode::Constant && instruction.result &&
                    instruction.result->type.kind == orbit::ir::TypeKind::String) ++stringConstants;
        assert(stringConstants == 3);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }


    {
        auto parsed = parseProgram("fn invert(flag: bool) -> bool { return !flag; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "logical_not"));
        assert(module.functions[0].blocks[0].instructions[0].opcode == orbit::ir::Opcode::Not);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }


    {
        auto parsed = parseProgram(
            "fn main(flag: bool) -> int {"
            " var result: int = 0;"
            " if (flag) { result = 10; } else { result = 20; }"
            " return result;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(lowering.lower(parsed.ast, module, "mutable_across_branches"));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }


    {
        auto parsed = parseProgram(
            "struct Person { name: string, age: int }"
            "fn main() -> int {"
            " var person: Person = Person { name: \"Ada\", age: 37 };"
            " person.age = 38;"
            " return person.age + person.age;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        if (!lowering.lower(parsed.ast, module, "struct_lowering")) { parsed.diagnostics.print(std::cerr, "struct-test"); assert(false); }
        assert(module.structTypes.size() == 1 && module.structTypes[0].fields.size() == 2);
        bool create = false, get = false, set = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions) {
                create |= instruction.opcode == orbit::ir::Opcode::StructCreate;
                get |= instruction.opcode == orbit::ir::Opcode::FieldGet;
                set |= instruction.opcode == orbit::ir::Opcode::FieldSet;
            }
        assert(create && get && set);
        orbit::ir::OptimizationReport optimization;
        assert(orbit::ir::optimize(module, optimization));
        bool fieldSetPreserved = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions)
                fieldSetPreserved |= instruction.opcode == orbit::ir::Opcode::FieldSet;
        assert(fieldSetPreserved);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "enum Direction { North, South, East, West }"
            "fn choose() -> Direction { return Direction.North; }"
            "fn main() -> int { let direction: Direction = choose(); return 1; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        if (!lowering.lower(parsed.ast, module, "enum_lowering")) { parsed.diagnostics.print(std::cerr, "enum-test"); assert(false); }
        assert(module.enumTypes.size() == 1 && module.enumTypes[0].variants.size() == 4);
        bool create = false;
        for (const auto& function : module.functions)
            for (const auto& block : function.blocks)
                for (const auto& instruction : block.instructions)
                    create |= instruction.opcode == orbit::ir::Opcode::EnumCreate;
        assert(create);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram(
            "fn collect() -> string {"
            " var result: string = \"\";"
            " for (character in \"Aé🙂\") { result += character; }"
            " return result;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        if (!lowering.lower(parsed.ast, module, "string_for_in")) { parsed.diagnostics.print(std::cerr, "string-for-in-test"); assert(false); }
        bool stringGet = false, length = false;
        for (const auto& block : module.functions[0].blocks)
            for (const auto& instruction : block.instructions) {
                stringGet |= instruction.opcode == orbit::ir::Opcode::StringGet;
                length |= instruction.opcode == orbit::ir::Opcode::Length;
            }
        assert(stringGet && length);
        orbit::ir::OptimizationReport optimization;
        assert(orbit::ir::optimize(module, optimization));
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        for (const std::string file : {"examples/struct_enum_ir_rev14_2.orb", "examples/string_for_in_ir_rev14_2.orb"}) {
            std::ifstream example(std::string(ORBIT_SOURCE_DIR) + "/" + file);
            assert(example.good());
            std::ostringstream source; source << example.rdbuf();
            auto parsed = parseProgram(source.str());
            orbit::ir::Module module;
            orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
            if (!lowering.lower(parsed.ast, module, file)) { parsed.diagnostics.print(std::cerr, file); assert(false); }
            std::vector<orbit::ir::VerificationError> errors;
            assert(orbit::ir::verify(module, errors));
        }
    }

    {
        auto parsed=parseProgram("fn main() -> int { let values: array = array(); push(values,12); let item=pop(values); let angle: float=sin(0.5)+cos(0.25); let whole: int=floor(angle); let converted: float=to_float(whole); print(\"IR intrinsic\",converted,item); return len(values); }");
        orbit::ir::Module module; orbit::ir::AstToIRLowering lowering(parsed.tokens,parsed.diagnostics);
        if(!lowering.lower(parsed.ast,module,"intrinsics")){parsed.diagnostics.print(std::cerr,"intrinsic-test");assert(false);}
        std::vector<orbit::ir::VerificationError> errors; assert(orbit::ir::verify(module,errors));
        bool print=false,sin=false,cos=false,floor=false,push=false,pop=false,cast=false;
        for(const auto& block:module.functions[0].blocks) for(const auto& ins:block.instructions){print|=ins.opcode==orbit::ir::Opcode::IntrinsicCall&&ins.symbol=="print";sin|=ins.opcode==orbit::ir::Opcode::IntrinsicCall&&ins.symbol=="sin";cos|=ins.opcode==orbit::ir::Opcode::IntrinsicCall&&ins.symbol=="cos";floor|=ins.opcode==orbit::ir::Opcode::IntrinsicCall&&ins.symbol=="floor";push|=ins.opcode==orbit::ir::Opcode::IntrinsicCall&&ins.symbol=="push";pop|=ins.opcode==orbit::ir::Opcode::IntrinsicCall&&ins.symbol=="pop";cast|=ins.opcode==orbit::ir::Opcode::IntToFloat;}
        assert(print&&sin&&cos&&floor&&push&&pop&&cast); orbit::ir::OptimizationReport opt; assert(orbit::ir::optimize(module,opt));
    }
    {
        auto parsed = parseProgram(
            "struct Chunk { heights: array }"
            "fn dump(chunk: Chunk) { for (height in chunk.heights) { print(height); } }"
            "fn main() -> int {"
            " var chunk = Chunk { heights: [1,2,3,4] };"
            " dump(chunk);"
            " for (height in chunk.heights) { print(height); }"
            " print(get(chunk.heights, 2));"
            " let text = to_string(42);"
            " write_text(\"world.txt\", text);"
            " return 0;"
            "}");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        if (!lowering.lower(parsed.ast, module, "rev5_struct_array")) {
            parsed.diagnostics.print(std::cerr, "rev5-struct-array"); assert(false);
        }
        assert(module.structTypes.size() == 1);
        assert(module.structTypes[0].fields[0].type == orbit::ir::Type::arrayType("i64"));
        bool fieldGet=false, arrayGet=false, toString=false, writeText=false;
        for (const auto& function : module.functions) for (const auto& block : function.blocks) for (const auto& ins : block.instructions) {
            fieldGet |= ins.opcode == orbit::ir::Opcode::FieldGet && ins.result && ins.result->type == orbit::ir::Type::arrayType("i64");
            arrayGet |= ins.opcode == orbit::ir::Opcode::ArrayGet;
            toString |= ins.opcode == orbit::ir::Opcode::IntrinsicCall && ins.symbol == "to_string";
            writeText |= ins.opcode == orbit::ir::Opcode::IntrinsicCall && ins.symbol == "write_text";
        }
        assert(fieldGet && arrayGet && toString && writeText);
        std::vector<orbit::ir::VerificationError> errors;
        assert(orbit::ir::verify(module, errors));
    }

    {
        auto parsed = parseProgram("fn main() -> int { let values = []; return 0; }");
        orbit::ir::Module module;
        orbit::ir::AstToIRLowering lowering(parsed.tokens, parsed.diagnostics);
        assert(!lowering.lower(parsed.ast, module, "rev5_empty_array"));
        assert(parsed.diagnostics.hasErrors());
        assert(parsed.diagnostics.diagnostics().back().message.find("empty array literal requires an explicit element type") != std::string::npos);
    }

    return 0;
}
