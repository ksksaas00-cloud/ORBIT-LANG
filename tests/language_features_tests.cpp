#include "orbit/diagnostic.hpp"
#include "orbit/lexer.hpp"
#include "orbit/parser.hpp"
#include "orbit/runtime.hpp"
#include "orbit/semantic.hpp"
#include <cassert>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifndef ORBIT_SOURCE_DIR
#define ORBIT_SOURCE_DIR "."
#endif

namespace {
bool execute(const std::string& source, std::string& output, std::string& errors) {
    orbit::DiagnosticEngine diagnostics;
    orbit::Lexer lexer(source, diagnostics, "language_features_rev141.orb");
    const auto tokens = lexer.scanTokens();
    orbit::Parser parser(tokens, diagnostics);
    if (!parser.parse()) { std::ostringstream e; diagnostics.print(e, "test"); errors=e.str(); return false; }
    orbit::SemanticAnalyzer semantic(tokens, diagnostics);
    if (!semantic.analyze()) { std::ostringstream e; diagnostics.print(e, "test"); errors=e.str(); return false; }
    std::ostringstream out;
    orbit::Interpreter interpreter(tokens, diagnostics, out);
    const bool ok = interpreter.run();
    output = out.str();
    if (diagnostics.hasErrors()) { std::ostringstream e; diagnostics.print(e, "test"); errors=e.str(); }
    return ok && !diagnostics.hasErrors();
}

bool executeExample(const std::string& relativePath, std::string& output, std::string& errors) {
    std::ifstream file(std::string(ORBIT_SOURCE_DIR) + "/" + relativePath, std::ios::binary);
    if (!file) { errors = "could not open example: " + relativePath; return false; }
    std::ostringstream source;
    source << file.rdbuf();
    return execute(source.str(), output, errors);
}
}

int main() {
    {
        std::string output, errors;
        assert(executeExample("examples/for_in_rev8.orb", output, errors));
        assert(output.find("total: 100") != std::string::npos);
    }
    {
        std::string output, errors;
        assert(executeExample("examples/array_utilities_rev8.orb", output, errors));
        assert(output.find("Original scores:") != std::string::npos);
        assert(output.find("Sorted names:") != std::string::npos);
    }
    {
        std::string output, errors;
        assert(executeExample("examples/data_types_076.orb", output, errors));
        assert(output.find("Player: ORBIT") != std::string::npos);
        assert(output.find("Position: 12 0") != std::string::npos);
    }
    {
        const std::string source = R"ORB(
fn main() -> int {
    let values: array = [10, 20, 30];
    var total: int = 0;
    for (value in values) { total += value; }
    print("sum:", total);
    return 0;
}
)ORB";
        std::string output, errors;
        assert(execute(source, output, errors));
        assert(output.find("sum: 60") != std::string::npos);
    }
    {
        const std::string source = R"ORB(
fn main() -> int {
    var values: array = [30, 10, 20];
    push(values, 40);
    insert(values, 1, 15);
    remove(values, 0);
    let ordered: array = array_sort(values);
    print("ordered:", join(ordered, ","));
    print("count:", len(values));
    return 0;
}
)ORB";
        std::string output, errors;
        assert(execute(source, output, errors));
        assert(output.find("ordered: 10,15,20,40") != std::string::npos);
        assert(output.find("count: 4") != std::string::npos);
    }
    {
        const std::string source = R"ORB(
struct Vec2 { x: int, y: int }
enum State { Idle, Moving, Paused }
struct Actor { name: string, position: Vec2, state: State, health: int }
fn main() -> int {
    let origin: Vec2 = Vec2 { x: 0, y: 0 };
    var actor: Actor = Actor { name: "ORBIT", position: origin, state: State.Moving, health: 100 };
    actor.position.x = 12;
    actor.health -= 10;
    print(actor.name, actor.position.x, actor.state, actor.health);
    return 0;
}
)ORB";
        std::string output, errors;
        assert(execute(source, output, errors));
        assert(output.find("ORBIT 12 State.Moving 90") != std::string::npos);
    }
    {
        const std::string source = R"ORB(
struct Person { name: string, age: int }
enum Status { Offline, Online, Busy }
fn currentStatus() -> Status { return Status.Online; }
fn main() -> int {
    var person: Person = Person { name: "Ada", age: 37 };
    person.age = 38;
    print("person:", person.age, person.name);
    print("status:", currentStatus());
    return 0;
}
)ORB";
        std::string output, errors;
        assert(execute(source, output, errors));
        assert(output.find("person: 38 Ada") != std::string::npos);
        assert(output.find("status: Status.Online") != std::string::npos);
    }
    {
        const std::string source = R"ORB(
fn main() -> int {
    let text: string = "AЖ";
    var count: int = 0;
    for (ch in text) { count += 1; }
    print("chars:", count);
    return 0;
}
)ORB";
        std::string output, errors;
        assert(execute(source, output, errors));
        assert(output.find("chars: 2") != std::string::npos);
    }
    return 0;
}
