#include "orbit/ast.hpp"
#include "orbit/formatter.hpp"
#include "orbit/diagnostic.hpp"
#include "orbit/lexer.hpp"
#include "orbit/module_loader.hpp"
#include "orbit/parser.hpp"
#include <cassert>
#include <sstream>
#include <filesystem>
#include <fstream>

int main() {
    const std::string source = "import std.io;\nfn add(a: int, b: int) -> int { return a+b; }\nfn main() -> int { let x: int = add(2, 3); return x; }\n";
    orbit::DiagnosticEngine diagnostics;
    orbit::Lexer lexer(source, diagnostics, "rev10_test.orb");
    auto tokens = lexer.scanTokens();
    orbit::Parser parser(tokens, diagnostics);
    assert(parser.parse());
    assert(!diagnostics.hasErrors());

    // Malformed type declarations must recover without stalling when
    // synchronizeStatement() stops at a statement keyword inside the type.
    for (const std::string malformed : {
             "struct P { x: int let mainValue = 1; } fn main() { return; }",
             "enum E { A let mainValue = 1; } fn main() { return; }",
             "struct P { x int } fn main() { return; }",
             "enum E { A B } fn main() { return; }"}) {
        orbit::DiagnosticEngine malformedDiagnostics;
        orbit::Lexer malformedLexer(malformed, malformedDiagnostics, "malformed_type.orb");
        const auto malformedTokens = malformedLexer.scanTokens();
        orbit::Parser malformedParser(malformedTokens, malformedDiagnostics);
        assert(!malformedParser.parse());
        assert(malformedDiagnostics.hasErrors());
        assert(malformedDiagnostics.diagnostics().size() < 32);
    }

    orbit::AstBuilder builder(tokens);
    const auto ast = builder.build();
    assert(ast.kind == orbit::AstNodeKind::Program);
    assert(ast.children.size() == 3);
    assert(ast.children[0].kind == orbit::AstNodeKind::ImportDeclaration);
    assert(ast.children[0].name == "std.io");
    assert(ast.children[1].kind == orbit::AstNodeKind::FunctionDeclaration);
    assert(ast.children[1].name == "add");
    assert(!ast.children[1].children.empty());
    assert(!ast.children[1].children[0].children.empty());

    std::ostringstream json;
    orbit::writeAstJson(ast, tokens, json);
    assert(json.str().find("FunctionDeclaration") != std::string::npos);
    assert(json.str().find("rev10_test.orb") != std::string::npos);

    const auto formatted = orbit::formatSource(source, tokens);
    assert(formatted.find("return a + b;") != std::string::npos);
    assert(formatted.find("fn main() -> int") != std::string::npos);
    orbit::DiagnosticEngine commentDiagnostics;
    const std::string commented = "fn main()->int{ // keep this comment\n return 0; } // trailing comment\n";
    orbit::Lexer commentLexer(commented, commentDiagnostics);
    const auto commentTokens = commentLexer.scanTokens();
    const auto commentFormatted = orbit::formatSource(commented, commentTokens);
    assert(commentFormatted.find("// keep this comment") != std::string::npos);
    assert(commentFormatted.find("// trailing comment") != std::string::npos);

    // AST inspection must remain memory-safe even when called directly on an
    // incomplete token stream (the normal CLI validates syntax first).
    orbit::DiagnosticEngine incompleteDiagnostics;
    orbit::Lexer incompleteLexer("fn unfinished() { if (true) { return 1;", incompleteDiagnostics, "incomplete.orb");
    const auto incompleteTokens = incompleteLexer.scanTokens();
    orbit::AstBuilder incompleteBuilder(incompleteTokens);
    const auto incompleteAst = incompleteBuilder.build();
    assert(incompleteAst.kind == orbit::AstNodeKind::Program);
    assert(incompleteAst.lastToken < incompleteTokens.size());

    orbit::DiagnosticEngine jsonDiagnostics;
    jsonDiagnostics.report({3, 2, 5, "file\"name.orb"}, "unexpected token\nnext line");
    std::ostringstream diagnosticJson;
    jsonDiagnostics.writeJson(diagnosticJson);
    assert(diagnosticJson.str().find("ORB0001") != std::string::npos);
    assert(diagnosticJson.str().find("file\\\"name.orb") != std::string::npos);
    assert(diagnosticJson.str().find("unexpected token\\nnext line") != std::string::npos);

    // Regression: imports from nested examples must resolve the project's stdlib.
    namespace fs = std::filesystem;
    const auto temp = fs::temp_directory_path() / "orbit_rev10_module_root_test";
    fs::remove_all(temp);
    fs::create_directories(temp / "examples");
    fs::create_directories(temp / "stdlib");
    { std::ofstream(temp / "CMakeLists.txt") << "project(test)\n"; }
    { std::ofstream(temp / "stdlib" / "ui.orb") << "fn ui_test() -> int { return 7; }\n"; }
    { std::ofstream(temp / "examples" / "main.orb") << "import ui;\nfn main() -> int { return ui_test(); }\n"; }
    orbit::DiagnosticEngine moduleDiagnostics;
    orbit::ModuleLoader loader(moduleDiagnostics);
    std::vector<orbit::Token> loaded;
    assert(loader.load(temp / "examples" / "main.orb", loaded));
    assert(!moduleDiagnostics.hasErrors());
    assert(!loaded.empty());
    orbit::Parser importedParser(loaded, moduleDiagnostics);
    assert(importedParser.parse());

    // A failed second load must clear the output instead of leaking tokens
    // from the previous successful module into the caller's next compilation.
    assert(!loader.load(temp / "examples" / "missing.orb", loaded));
    assert(loaded.empty());
    fs::remove_all(temp);
    return 0;
}
