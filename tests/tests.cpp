#include "orbit/lexer.hpp"
#include "orbit/module_loader.hpp"
#include "orbit/input_state.hpp"
#include "orbit/parser.hpp"
#include "orbit/runtime.hpp"
#include "orbit/semantic.hpp"
#include "orbit/terminal/terminal.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

static bool semanticFails(const std::string& source) {
    orbit::DiagnosticEngine diagnostics;
    orbit::Lexer lexer(source, diagnostics);
    auto tokens = lexer.scanTokens();
    orbit::Parser parser(tokens, diagnostics);
    if (parser.parse()) {
        orbit::SemanticAnalyzer analyzer(tokens, diagnostics);
        analyzer.analyze();
    }
    return diagnostics.hasErrors();
}

static std::string runProgram(const std::string& source, bool& failed, const std::string& inputText = {}) {
    orbit::DiagnosticEngine diagnostics;
    orbit::Lexer lexer(source, diagnostics);
    auto tokens = lexer.scanTokens();
    orbit::Parser parser(tokens, diagnostics);
    if (parser.parse()) {
        orbit::SemanticAnalyzer semantic(tokens, diagnostics);
        if (semantic.analyze()) {
            std::ostringstream output;
            std::istringstream input(inputText);
            orbit::Interpreter interpreter(tokens, diagnostics, output, input);
            interpreter.run();
            failed = diagnostics.hasErrors();
            return output.str();
        }
    }
    failed = diagnostics.hasErrors();
    return {};
}

int main() {
    {
        // Polling one window must not erase edge events belonging to another.
        orbit::detail::InputEdgeState firstWindow;
        orbit::detail::InputEdgeState secondWindow;

        firstWindow.beginPoll();
        firstWindow.pressKeyNow(26); // W
        secondWindow.queueKeyPress(44); // Space
        secondWindow.queueMousePress(1); // Left button

        assert(firstWindow.keyPressed(26));
        assert(!firstWindow.keyPressed(44));

        // The second window receives its queued events on its own poll.
        secondWindow.beginPoll();
        assert(secondWindow.keyPressed(44));
        assert(secondWindow.mousePressed(1));

        // A subsequent poll advances only the polled window's edge state.
        firstWindow.beginPoll();
        assert(!firstWindow.keyPressed(26));
        assert(secondWindow.keyPressed(44));
        secondWindow.beginPoll();
        assert(!secondWindow.keyPressed(44));
        assert(!secondWindow.mousePressed(1));

        // Focus loss must discard both already-visible and queued presses.
        firstWindow.pressKeyNow(26);
        firstWindow.queueKeyPress(44);
        firstWindow.pressMouseButtonNow(1);
        firstWindow.queueMousePress(3);
        firstWindow.clearAll();
        firstWindow.beginPoll();
        assert(!firstWindow.keyPressed(26));
        assert(!firstWindow.keyPressed(44));
        assert(!firstWindow.mousePressed(1));
        assert(!firstWindow.mousePressed(3));

        // Losing mouse focus must not clear keyboard edge state.
        secondWindow.pressKeyNow(26);
        secondWindow.pressMouseButtonNow(1);
        secondWindow.queueMousePress(3);
        secondWindow.clearMouse();
        assert(secondWindow.keyPressed(26));
        assert(!secondWindow.mousePressed(1));
        secondWindow.beginPoll();
        assert(!secondWindow.mousePressed(3));
    }
    {
        orbit::DiagnosticEngine d;
        orbit::Lexer l("fn main() -> int { return 0; }", d);
        auto t = l.scanTokens();
        assert(!d.hasErrors());
        assert(t.front().kind == orbit::TokenKind::KwFn);
        assert(t.back().kind == orbit::TokenKind::EndOfFile);
    }
    {
        orbit::DiagnosticEngine d;
        orbit::Lexer l("fn main() -> int { return 0; }", d);
        auto t = l.scanTokens();
        orbit::Parser p(t, d);
        assert(p.parse());
    }
    {
        // Lexer scans are stable and do not append a second EOF token.
        orbit::DiagnosticEngine d;
        orbit::Lexer lexer("let value = 12.5; // comment\n", d);
        const auto first = lexer.scanTokens();
        const auto second = lexer.scanTokens();
        assert(first.size() == second.size());
        assert(first.back().kind == orbit::TokenKind::EndOfFile);
        assert(second.back().kind == orbit::TokenKind::EndOfFile);
        assert(!d.hasErrors());
    }
    {
        const std::string valid =
            "struct Point { x: int, y: int } enum State { Ready, Busy } "
            "fn choose(flag: bool, values: array) -> int { "
            "let p: Point = Point { x: values[0], y: 2 + 3 * 4 }; "
            "var total: int = (p.x + p.y) * 2; "
            "if (flag && total >= 10 || false) { total += 1; } "
            "for (var i: int = 0; i < 3; i += 1) { total = total + i; } "
            "return total; }";
        orbit::DiagnosticEngine d;
        orbit::Lexer lexer(valid, d);
        auto tokens = lexer.scanTokens();
        orbit::Parser parser(tokens, d);
        assert(parser.parse());
        assert(!d.hasErrors());
    }
    {
        const std::vector<std::string> invalidPrograms = {
            "fn main() -> int { let value: int = 1 + ; return 0; }",
            "fn main() -> int { print(1, ); return 0; }",
            "fn main() -> int { if () return 0; return 1; }",
            "fn main() -> int { (1 + 2) = 3; return 0; }",
            "fn main() -> int { let values: array = [1, 2; return 0; }",
            "fn same(a: int, a: int) -> int { return a; }"
        };
        for (const auto& source : invalidPrograms) {
            orbit::DiagnosticEngine d;
            orbit::Lexer lexer(source, d);
            auto tokens = lexer.scanTokens();
            orbit::Parser parser(tokens, d);
            assert(!parser.parse());
            assert(d.hasErrors());
        }
    }
    {
        // A malformed statement must not hide later syntax errors in the block.
        orbit::DiagnosticEngine d;
        orbit::Lexer lexer(
            "fn main() -> int { let first = 1 + ; let second = 2 * ; return 0; }", d);
        auto tokens = lexer.scanTokens();
        orbit::Parser parser(tokens, d);
        assert(!parser.parse());
        assert(d.diagnostics().size() == 2);
    }
    {
        const std::string valid = "fn main() -> int { let name: string = \"ORBIT\"; var count: int = 3; print(name); count = 4; return 0; }";
        assert(!semanticFails(valid));
    }
    assert(!semanticFails("fn main() -> int { let ok: bool = og_init(\"demo\", 640, 480); og_clear(0, 0, 0); og_pixel(1, 2, 255, 0, 0); og_line(0, 0, 10, 10, 255, 255, 255); og_rect(1, 2, 3, 4, 5, 6, 7); og_frame(1, 2, 3, 4, 1, 5, 6, 7); og_text(1, 2, \"hi\", 255, 255, 255, 2); og_present(); og_delay(1); og_shutdown(); return 0; }"));
    assert(semanticFails("fn main() -> int { og_pixel(1, 2); return 0; }"));
    assert(semanticFails("fn main() -> int { let x: int = \"wrong\"; return 0; }"));
    assert(semanticFails("fn main() -> int { let x: int = 1; let x: int = 2; return 0; }"));
    assert(semanticFails("fn main() -> int { let x: int = 1; x = 2; return 0; }"));
    assert(semanticFails("fn main() -> int { print(missing); return 0; }"));
    assert(!semanticFails("fn main() -> int { let window: int = gfx_window(\"demo\", 800, 600); "
                          "while (gfx_poll(window)) { gfx_clear(window, 0, 0, 0); "
                          "gfx_rect(window, 10, 10, 100, 100, 255, 0, 0); gfx_present(window); } "
                          "gfx_close(window); return 0; }"));
    assert(semanticFails("fn main() -> int { let window: int = gfx_window(\"demo\", 800); return 0; }"));
    assert(!semanticFails("fn main() -> int { let window: int = og_window.create(\"demo\", 800, 600); "
                          "while (og_window.poll(window)) { og_window.clear(window, 0, 0, 0); "
                          "og_window.rect(window, 10, 10, 100, 100, 255, 0, 0); "
                          "og_window.present(window); } og_window.close(window); return 0; }"));
    assert(semanticFails("fn main() -> int { let window: int = og_window.create(\"demo\", 800); return 0; }"));
    assert(!semanticFails("fn main() -> int { let window: int = og_window.create(\"3D\", 800, 600); "
                          "og3d.camera(window, 0, 0, 0, 0, 0, 90); "
                          "og3d.cube(window, 0, 0, 5, 2, 40, 160, 255); return 0; }"));
    assert(!semanticFails("fn main() -> int { let window: int = og_window.create(\"3D\", 800, 600); "
                          "og3d.triangle(window, -1, -1, 5, 1, -1, 5, 0, 1, 5, 255, 80, 40); "
                          "og3d.solid_cube(window, 0, 0, 8, 2, 40, 160, 255); return 0; }"));
    assert(!semanticFails("fn main() -> int { let window: int = og_window.create(\"control\", 800, 600); "
                          "og3d.set_render_distance(window, 250); og3d.set_wireframe(window, false); "
                          "og3d.set_vsync(window, true); og3d.set_fps_limit(window, 60); return 0; }"));
    assert(semanticFails("fn main() -> int { let window: int = og_window.create(\"bad\", 800, 600); "
                         "og3d.triangle(window, 0, 0, 1); return 0; }"));
    assert(!semanticFails("fn main() -> int { const scale: int = 1000; let angle: int = 90; print(sin1000(angle)); print(cos1000(angle)); print(lerp(0, 10, 0.5)); print(map_range(5, 0, 10, 0, 100)); return 0; }"));
    assert(!semanticFails("fn main() -> int { assert(true, \"must pass\"); return 0; }"));
    assert(semanticFails("fn main() -> int { const fixed: int = 1; fixed = 2; return 0; }"));
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { const fixed: int = 7; var total: int = 0; "
            "for (var i: int = 0; i < 5; i += 1) { total += i; } "
            "loop { total += 1; if (total >= 18) { break; } } "
            "print(fixed, total, sin1000(90), cos1000(180), lerp(10, 20, 0.5), map_range(5, 0, 10, 0, 100)); "
            "print(count(\"orbit orbit\", \"orbit\"), pad_left(\"7\", 3, \"0\"), is_even(8), is_odd(9), sign(-4), is_finite(2.5)); "
            "assert(true, \"math ok\"); return 0; }", failed);
        assert(!failed);
        assert(output == "7 18 1000 -1000 15 50\n2 007 true true -1 true\n");
    }
    assert(semanticFails("fn main() -> int { let files: array = list_dir(); return 0; }"));
    assert(semanticFails("fn main() -> int { let ok: bool = copy_file(\"a\"); return 0; }"));
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let name: string = path_filename(1); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { write_text(\"orbit_075_file_test.tmp\", \"abc\"); "
            "print(file_size(\"orbit_075_file_test.tmp\"), is_dir(current_dir())); "
            "make_dir(\"orbit_075_dir_test\"); print(is_dir(\"orbit_075_dir_test\")); "
            "file_delete(\"orbit_075_file_test.tmp\"); file_delete(\"orbit_075_dir_test\"); return 0; }", failed);
        assert(!failed);
        assert(output == "3 true\ntrue\n");
    }
    {
        namespace fs = std::filesystem;
        const auto originalDirectory = fs::current_path();
        const auto sandboxDirectory = fs::temp_directory_path() / "orbit_rev7_fs_test_root";
        std::error_code cleanupError;
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::create_directories(sandboxDirectory);
        fs::current_path(sandboxDirectory);
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { "
            "make_dir(\"orbit_rev7_fs_test/sub\"); "
            "write_lines(\"orbit_rev7_fs_test/notes.txt\", [\"alpha\", \"Привет\", \"omega\"]); "
            "let lines: array = read_lines(\"orbit_rev7_fs_test/notes.txt\"); "
            "let entries: array = list_dir(\"orbit_rev7_fs_test\"); "
            "print(len(lines), get(lines, 1)); "
            "print(is_file(\"orbit_rev7_fs_test/notes.txt\"), is_dir(\"orbit_rev7_fs_test/sub\"), len(entries)); "
            "print(path_filename(\"folder/note.orb\"), path_stem(\"folder/note.orb\"), path_extension(\"folder/note.orb\"), path_parent(\"folder/note.orb\")); "
            "print(path_filename(path_join(\"orbit_rev7_fs_test\", \"sub/../notes.txt\")), path_is_absolute(path_absolute(\"orbit_rev7_fs_test\"))); "
            "copy_file(\"orbit_rev7_fs_test/notes.txt\", \"orbit_rev7_fs_test/copy.txt\"); "
            "rename_path(\"orbit_rev7_fs_test/copy.txt\", \"orbit_rev7_fs_test/moved.txt\"); "
            "print(file_exists(\"orbit_rev7_fs_test/moved.txt\"), file_size(\"orbit_rev7_fs_test/moved.txt\")); "
            "file_delete(\"orbit_rev7_fs_test/moved.txt\"); file_delete(\"orbit_rev7_fs_test/notes.txt\"); "
            "file_delete(\"orbit_rev7_fs_test/sub\"); file_delete(\"orbit_rev7_fs_test\"); return 0; }", failed);
        fs::current_path(originalDirectory);
        fs::remove_all(sandboxDirectory, cleanupError);
        assert(!failed);
        assert(output == "3 Привет\ntrue true 2\nnote.orb note .orb folder\nnotes.txt true\ntrue 25\n");
    }
    assert(semanticFails("fn main() -> int { let window: int = og_window.create(\"3D\", 800, 600); "
                          "og3d.cube(window, 0, 0, 5, 2, 255, 255); return 0; }"));
    assert(semanticFails("fn main() -> int { { let inside: int = 1; } print(inside); return 0; }"));
    {
        orbit::DiagnosticEngine d;
        orbit::Lexer l("fn main() -> int { print(\"escaped \\\"quote\\\"\"); return 0; }", d);
        auto t = l.scanTokens();
        assert(!d.hasErrors());
        orbit::Parser parser(t, d);
        assert(parser.parse());
    }
    {
        orbit::DiagnosticEngine d;
        orbit::Lexer l("@", d);
        l.scanTokens();
        assert(d.hasErrors());
    }
    {
        namespace fs = std::filesystem;
        const auto originalDirectory = fs::current_path();
        const auto sandboxDirectory = fs::temp_directory_path() / "orbit_rev9_modules_test";
        std::error_code cleanupError;
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::create_directories(sandboxDirectory / "helpers", cleanupError);
        assert(!cleanupError);
        {
            std::ofstream shared(sandboxDirectory / "helpers" / "shared.orb", std::ios::binary);
            shared << "fn decorate(name: string) -> string { return upper(name); }\n";
            std::ofstream helper(sandboxDirectory / "helpers" / "greet.orb", std::ios::binary);
            helper << "import helpers.shared;\nfn greet(name: string) { print(\"Hello \" + decorate(name)); }\n";
            std::ofstream mainFile(sandboxDirectory / "main.orb", std::ios::binary);
            mainFile << "import std.io;\nimport helpers.greet;\nimport helpers.greet;\n"
                        "fn main() -> int { greet(\"orbit\"); return 0; }\n";
        }
        orbit::DiagnosticEngine diagnostics;
        std::vector<orbit::Token> tokens;
        orbit::ModuleLoader loader(diagnostics);
        assert(loader.load(sandboxDirectory / "main.orb", tokens));
        assert(!diagnostics.hasErrors());
        orbit::Parser parser(tokens, diagnostics);
        assert(parser.parse());
        orbit::SemanticAnalyzer semantic(tokens, diagnostics);
        assert(semantic.analyze());
        std::ostringstream output;
        std::istringstream input;
        orbit::Interpreter interpreter(tokens, diagnostics, output, input);
        assert(interpreter.run());
        assert(output.str() == "Hello ORBIT\n");
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::current_path(originalDirectory);
    }
    {
        namespace fs = std::filesystem;
        const auto sandboxDirectory = fs::temp_directory_path() / "orbit_rev9_project_search_test";
        std::error_code cleanupError;
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::create_directories(sandboxDirectory / "src", cleanupError);
        fs::create_directories(sandboxDirectory / "modules", cleanupError);
        assert(!cleanupError);
        { std::ofstream module(sandboxDirectory / "modules" / "util.orb"); module << "fn util_value() -> int { return 9; }"; }
        { std::ofstream mainFile(sandboxDirectory / "src" / "main.orb"); mainFile << "import util; fn main() -> int { let value: int = util_value(); return value; }"; }
        orbit::DiagnosticEngine diagnostics;
        std::vector<orbit::Token> tokens;
        orbit::ModuleLoader loader(diagnostics);
        assert(loader.load(sandboxDirectory / "src" / "main.orb", tokens));
        orbit::Parser parser(tokens, diagnostics);
        assert(parser.parse());
        orbit::SemanticAnalyzer semantic(tokens, diagnostics);
        assert(semantic.analyze());
        fs::remove_all(sandboxDirectory, cleanupError);
    }
    {
        namespace fs = std::filesystem;
        const auto sandboxDirectory = fs::temp_directory_path() / "orbit_rev9_missing_module_test";
        std::error_code cleanupError;
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::create_directories(sandboxDirectory, cleanupError);
        assert(!cleanupError);
        { std::ofstream mainFile(sandboxDirectory / "main.orb"); mainFile << "import does.not.exist; fn main() -> int { return 0; }"; }
        orbit::DiagnosticEngine diagnostics;
        std::vector<orbit::Token> tokens;
        orbit::ModuleLoader loader(diagnostics);
        assert(!loader.load(sandboxDirectory / "main.orb", tokens));
        assert(diagnostics.hasErrors());
        assert(diagnostics.diagnostics().front().message.find("was not found") != std::string::npos);
        fs::remove_all(sandboxDirectory, cleanupError);
    }
    {
        namespace fs = std::filesystem;
        const auto sandboxDirectory = fs::temp_directory_path() / "orbit_rev9_source_location_test";
        std::error_code cleanupError;
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::create_directories(sandboxDirectory, cleanupError);
        assert(!cleanupError);
        { std::ofstream module(sandboxDirectory / "broken.orb"); module << "fn broken( { }"; }
        { std::ofstream mainFile(sandboxDirectory / "main.orb"); mainFile << "import broken; fn main() -> int { return 0; }"; }
        orbit::DiagnosticEngine diagnostics;
        std::vector<orbit::Token> tokens;
        orbit::ModuleLoader loader(diagnostics);
        assert(loader.load(sandboxDirectory / "main.orb", tokens));
        orbit::Parser parser(tokens, diagnostics);
        assert(!parser.parse());
        assert(diagnostics.hasErrors());
        assert(diagnostics.diagnostics().front().location.sourceFile.find("broken.orb") != std::string::npos);
        fs::remove_all(sandboxDirectory, cleanupError);
    }
    {
        namespace fs = std::filesystem;
        const auto sandboxDirectory = fs::temp_directory_path() / "orbit_rev9_module_cycle_test";
        std::error_code cleanupError;
        fs::remove_all(sandboxDirectory, cleanupError);
        fs::create_directories(sandboxDirectory, cleanupError);
        assert(!cleanupError);
        { std::ofstream a(sandboxDirectory / "a.orb"); a << "import b; fn a() {} fn main() -> int { return 0; }"; }
        { std::ofstream b(sandboxDirectory / "b.orb"); b << "import a; fn b() {}"; }
        orbit::DiagnosticEngine diagnostics;
        std::vector<orbit::Token> tokens;
        orbit::ModuleLoader loader(diagnostics);
        assert(!loader.load(sandboxDirectory / "a.orb", tokens));
        assert(diagnostics.hasErrors());
        assert(diagnostics.diagnostics().front().message.find("cyclic module import") != std::string::npos);
        fs::remove_all(sandboxDirectory, cleanupError);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "import std.io; fn main() -> int { let name: string = \"ORBIT\"; var n: int = 2; "
            "print(\"Hello \" + name); print(\"sum:\", n + 3 * 4); return 0; }", failed);
        assert(!failed);
        assert(output == "Hello ORBIT\nsum: 14\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { var x: int = 8; x = x / 2; print(x); return 0; }", failed);
        assert(!failed);
        assert(output == "4\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { var i: int = 0; var total = 0; "
            "while (i < 5) { if (i == 2) { i += 1; continue; } total += i; i += 1; } "
            "print(total); return 0; }", failed);
        assert(!failed);
        assert(output == "8\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { for (var i: int = 0; i < 5; i += 1) { "
            "if (i == 3) { break; } print(i); } return 0; }", failed);
        assert(!failed);
        assert(output == "0\n1\n2\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let name = input(); if (name == \"ORBIT\" && 3 < 4) { "
            "print(\"ACCESS GRANTED\"); } else { print(\"ACCESS DENIED\"); } return 0; }",
            failed, "ORBIT\n");
        assert(!failed);
        assert(output == "ACCESS GRANTED\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let a = 12; let b = 30; let total = a + b * 2; "
            "print(total); if (\"alpha\" < \"beta\") { print(\"ORDERED\"); } return 0; }", failed);
        assert(!failed);
        assert(output == "72\nORDERED\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let skipped = true || input() == \"x\"; "
            "let next = input(); print(skipped, next); return 0; }", failed, "still-here\n");
        assert(!failed);
        assert(output == "true still-here\n");
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { break; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn add(a: int, b: int) -> int { return a + b; } "
            "fn twice(value: int) -> int { return add(value, value); } "
            "fn main() -> int { let result: int = twice(21); print(result); return 0; }", failed);
        assert(!failed);
        assert(output == "42\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn factorial(n: int) -> int { if (n <= 1) { return 1; } "
            "return n * factorial(n - 1); } "
            "fn main() -> int { print(factorial(6)); return 0; }", failed);
        assert(!failed);
        assert(output == "720\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn announce(message: string) { print(message); } "
            "fn main() -> int { announce(\"ORBIT 0.5\"); return 0; }", failed);
        assert(!failed);
        assert(output == "ORBIT 0.5\n");
    }
    assert(semanticFails("fn add(a: int, b: int) -> int { return a + b; } fn main() -> int { print(add(1)); return 0; }"));
    // Commas inside structure literals must not split an outer built-in call.
    assert(!semanticFails("struct P { x: int, y: int } fn main() -> int { var a: array = array(); insert(a, 0, P { x: 1, y: 2 }); return 0; }"));
    // A structure literal must not terminate the surrounding expression/function scope.
    assert(!semanticFails("struct P { x: int, y: int } fn main() -> int { var p: P = P { x: 1, y: 2 }; return 0; }"));
    // Return annotations must be preserved for ordinary functions and main.
    assert(!semanticFails("fn f() -> int { return 1; } fn main() -> int { print(f()); return 0; }"));
    assert(!semanticFails("fn main() -> int { return 0; }"));
    // Structure literals passed to user functions are one argument, regardless of field count.
    assert(!semanticFails("struct P { x: int, y: int } fn read(p: P) -> int { return p.x; } fn main() -> int { print(read(P { x: 1, y: 2 })); return 0; }"));
    assert(!semanticFails("struct P { x: int, y: int } fn make() -> P { return P { x: 1, y: 2 }; } fn main() -> int { let p: P = make(); return 0; }"));
    assert(!semanticFails("struct P { x: int, y: int } fn sum(a: int, b: int) -> int { return a + b; } fn main() -> int { let p: P = P { x: sum(1, 2), y: sum(3, 4) }; return 0; }"));
    assert(semanticFails("struct P { x: int, y: int } fn main() -> int { var a: array = array(); insert(a, 0, P { x: 1, y: 2 }, 99); return 0; }"));
    assert(semanticFails("fn same() -> int { return 1; } fn same() -> int { return 2; } fn main() -> int { return 0; }"));
    assert(semanticFails("fn main() -> int { let value: mystery = 1; return 0; }"));
    assert(semanticFails("fn main() -> int { let value: void = 1; return 0; }"));
    assert(semanticFails("fn bad(value: void) -> int { return 1; } fn main() -> int { return 0; }"));
    assert(semanticFails("fn bad() -> mystery { return 1; } fn main() -> int { return 0; }"));
    assert(semanticFails("fn bad() -> int { return \"wrong\"; } fn main() -> int { return 0; }"));
    assert(semanticFails("fn bad() -> void { return 1; } fn main() -> int { return 0; }"));
    assert(semanticFails("fn bad() -> int { return; } fn main() -> int { return 0; }"));
    assert(semanticFails("fn announce() { print(\"hello\"); } fn main() -> int { print(announce()); return 0; }"));
    assert(semanticFails("fn announce() { print(\"hello\"); } fn main() -> int { let value: int = announce(); return 0; }"));
    assert(semanticFails("fn add(a: int) -> int { return a; } fn main() -> int { print(add(\"bad\")); return 0; }"));
    // REV8 Stage 3: get/pop/remove preserve statically known array element types.
    assert(!semanticFails("fn take_int(value: int) { } fn main() -> int { let values: array = [10, 20, 30]; take_int(get(values, 1)); return 0; }"));
    assert(semanticFails("fn take_int(value: int) { } fn main() -> int { let values: array = [\"a\", \"b\"]; take_int(get(values, 0)); return 0; }"));
    assert(!semanticFails("fn take_int(value: int) { } fn main() -> int { var values: array = array(); push(values, 42); take_int(get(values, 0)); return 0; }"));
    assert(!semanticFails("fn take_int(value: int) { } fn main() -> int { var values: array = array(); values[0] = 42; take_int(get(values, 0)); return 0; }"));
    assert(!semanticFails(R"ORBIT(fn take_string(value: string) { } fn main() -> int { let words: array = split("red,blue", ","); take_string(get(words, 1)); return 0; })ORBIT"));
    assert(!semanticFails("fn take_float(value: float) { } fn main() -> int { let values: array = array_concat([1, 2], [3.5]); take_float(get(values, 0)); return 0; }"));
    assert(!semanticFails("fn take_int(value: int) { } fn main() -> int { let values: array = [1, 2, 3]; let sliced: array = array_slice(values, 0, 2); take_int(get(sliced, 1)); return 0; }"));
    assert(!semanticFails("fn take_int(value: int) { } fn main() -> int { let values: array = [1, 2, 3]; take_int(remove(values, 1)); return 0; }"));
    assert(!semanticFails("fn take_int(value: int) { } fn main() -> int { var values: array = array(); insert(values, 0, 7); set(values, 0, 8); take_int(pop(values)); return 0; }"));
    assert(!semanticFails("enum Mode { Off, On } fn take_mode(value: Mode) { } fn main() -> int { let modes: array = [Mode.Off, Mode.On]; take_mode(get(modes, 1)); return 0; }"));
    assert(semanticFails("fn take_int(value: int) { } fn main() -> int { let words: array = [\"red\", \"blue\"]; take_int(remove(words, 0)); return 0; }"));
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { var values: array = array(); push(values, 12); push(values, 24); "
            "print(get(values, 0), pop(values), remove([7, 8, 9], 1)); return 0; }", failed);
        assert(!failed);
        assert(output == "12 24 8\n");
    }
    assert(semanticFails("fn main() -> int { print(unknown_function(1)); return 0; }"));
    {
        bool failed = false;
        (void)runProgram("fn broken() -> int { return; } fn main() -> int { print(broken()); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn broken() -> void { return 2; } fn main() -> int { broken(); return 0; }", failed);
        assert(failed);
    }
    {
        orbit::DiagnosticEngine diagnostics;
        orbit::Lexer lexer("fn fail() -> int { let x: int = 1 / 0; return x; } fn main() -> int { print(fail()); return 0; }", diagnostics);
        auto tokens = lexer.scanTokens();
        orbit::Parser parser(tokens, diagnostics);
        assert(parser.parse());
        orbit::SemanticAnalyzer semantic(tokens, diagnostics);
        assert(semantic.analyze());
        std::ostringstream output;
        std::istringstream input;
        orbit::Interpreter interpreter(tokens, diagnostics, output, input);
        assert(!interpreter.run());
        assert(diagnostics.hasErrors());
        assert(diagnostics.diagnostics().size() == 1);
        assert(diagnostics.diagnostics().front().message == "division by zero");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "command greet(name: string) { print(upper(name)); } "
            "fn main() -> int { greet(\"orbit\"); print(sqrt(81), pow(2, 5), len(\"orbit\")); "
            "print(replace(\"orbit lang\", \"lang\", \"0.7\")); return 0; }", failed);
        assert(!failed);
        assert(output == "ORBIT\n9 32 5\norbit 0.7\n");
    }
    assert(!semanticFails("fn main() -> int { let size: int = len(\"abc\"); let ok: bool = contains(\"orbit\", \"bit\"); return 0; }"));
    assert(semanticFails("fn main() -> int { let x = pow(2); return 0; }"));
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let raw: string = \"{\\\"content\\\":\\\"hello\\\"}\"; "
            "print(json_get_string(raw, \"content\")); print(json_escape(\"a\\nb\")); return 0; }", failed);
        assert(!failed);
        assert(output.find("hello") != std::string::npos);
        assert(output.find("a\\nb") != std::string::npos);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { print(type_of(42)); print(trim(\"  orbit  \")); "
            "print(index_of(\"orbit lang\", \"lang\")); print(repeat(\"xo\", 3)); "
            "print(clamp(12, 0, 10)); return 0; }", failed);
        assert(!failed);
        assert(output == "int\norbit\n6\nxoxoxo\n10\n");
    }
    assert(!semanticFails("fn main() -> int { let response: string = http_post(\"http://127.0.0.1:1234/test\", \"{}\"); let safe: string = json_escape(response); return 0; }"));
    assert(!semanticFails(
        "struct Vec2 { x: int, y: int } enum State { Idle, Running, Moving } "
        "struct Actor { name: string, position: Vec2, state: State } "
        "fn main() -> int { var values: array = [1, 2, 3]; values[1] = 7; push(values, 9); "
        "let p: Vec2 = Vec2 { x: 4, y: 5 }; var a: Actor = Actor { name: \"A\", position: p, state: State.Running }; "
        "a.position.x = 8; print(values, a.name, a.position.x, a.state); return 0; }"));
    {
        bool failed = false;
        const auto output = runProgram(
            "struct Vec2 { x: int, y: int } enum State { Idle, Running, Moving } "
            "struct Actor { name: string, position: Vec2, state: State, hp: int } "
            "fn sum(items: array) -> int { var total: int = 0; for (var i: int = 0; i < len(items); i += 1) { total += items[i]; } return total; } "
            "fn main() -> int { var nums: array = [2, 4, 6]; nums[1] = 5; push(nums, 8); insert(nums, 1, 3); "
            "let origin: Vec2 = Vec2 { x: 1, y: 2 }; var actor: Actor = Actor { name: \"Nova\", position: origin, state: State.Moving, hp: 90 }; "
            "actor.position.x = 7; actor.hp -= 5; print(nums); print(sum(nums), len(nums)); "
            "print(actor.name, actor.position.x, actor.state, actor.hp, type_of(nums)); "
            "print(remove(nums, 0), pop(nums)); clear(nums); print(is_empty(nums)); return 0; }", failed);
        assert(!failed);
        assert(output == "[2, 3, 5, 6, 8]\n24 5\nNova 7 State.Moving 85 array\n2 8\ntrue\n");
    }
    {
        bool failed = false;
        (void)runProgram("struct Vec2 { x: int, y: int } fn main() -> int { let p: Vec2 = Vec2 { x: 1 }; return 0; }", failed);
        assert(failed);
    }
    assert(semanticFails("struct Pair { x: int, x: int } fn main() -> int { return 0; }"));
    assert(semanticFails("enum Mode { On, On } fn main() -> int { return 0; }"));
    {
        bool failed = false;
        (void)runProgram("struct Pair { x: int } fn main() -> int { var p: Pair = Pair { x: 1 }; p.x = \"bad\"; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("enum Mode { Off, On } fn main() -> int { let m: Mode = Mode.Unknown; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "enum Mode { Off, On } fn main() -> int { var a: array = [1, 2, 3]; "
            "print(contains(a, 2), index_of(a, 3), has(a, 2)); "
            "let first: Mode = Mode.On; let second: Mode = Mode.On; "
            "print(first == second, type_of(first)); return 0; }", failed);
        assert(!failed);
        assert(output == "true 2 true\ntrue Mode\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "enum Status { Ready, Working } struct Item { id: int, name: string, active: bool } "
            "fn main() -> int { let state: Status = Status.Working; "
            "let item: Item = Item { id: 7, name: \"Nova\", active: true }; "
            "var values: array = [10, 20, 30]; "
            "print(type_of(state)); print(has_index(values, 0), has_index(values, 9)); "
            "print(item); return 0; }", failed);
        assert(!failed);
        assert(output == "Status\ntrue false\nItem{active: true, id: 7, name: Nova}\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { var matrix: array = [[1, 2, 3], [4, 5, 6], [7, 8, 9]]; "
            "print(matrix[0][0], matrix[0][1], matrix[1][2], matrix[2][2]); "
            "matrix[1][1] = 500; print(matrix); return 0; }", failed);
        assert(!failed);
        assert(output == "1 2 6 9\n[[1, 2, 3], [4, 500, 6], [7, 8, 9]]\n");
    }
    assert(!semanticFails("fn main() -> int { let w: int = og_window.create(\"input test\", 640, 480); "
                          "let down: bool = og_input.key_down(w, \"W\"); "
                          "let pressed: bool = og_input.key_pressed(w, \"Space\"); "
                          "let mx: int = og_input.mouse_x(w); let my: int = og_input.mouse_y(w); "
                          "let mb: bool = og_input.mouse_down(w, 1); "
                          "let mp: bool = og_input.mouse_pressed(w, 1); og_window.close(w); return 0; }"));
    assert(semanticFails("fn main() -> int { let w: int = og_window.create(\"input test\", 640, 480); "
                         "let down: bool = og_input.key_down(w); return 0; }"));
    assert(semanticFails("fn main() -> int { let a = og3d_asset.Create(); og3d_asset.SetVertex(a, 0, 1, 2); return 0; }"));
    {
        // `app run` resolves package resources from the app directory and restores
        // the terminal's original working directory after the app exits.
        namespace fs = std::filesystem;
        const fs::path original = fs::current_path();
        const fs::path root = fs::temp_directory_path() / "orbit_terminal_app_cwd_test";
        std::error_code ec;
        fs::remove_all(root, ec);
        const fs::path appDir = root / "apps" / "Maze";
        fs::create_directories(appDir / "assets");
        {
            std::ofstream manifest(appDir / "app.oapp", std::ios::binary);
            manifest << "format=ORBIT_APP\nname=Maze\nversion=0.1.0\nentry=main.orb\n";
        }
        {
            std::ofstream source(appDir / "main.orb", std::ios::binary);
            source << "fn main() -> int { print(current_dir()); "
                      "let mesh = og3d_asset.Load(\"assets/check.orbasset\"); "
                      "print(og3d_asset.VertexCount(mesh)); og3d_asset.Unload(mesh); return 0; }\n";
        }
        {
            std::ofstream asset(appDir / "assets" / "check.orbasset", std::ios::binary);
            asset << "ORBIT_ASSET 1\nNAME \"check\"\nCOLOR 1 2 3\n"
                     "VERTICES 0\nTRIANGLES 0\n";
        }
        fs::current_path(root);
        std::istringstream commands("app run Maze\npwd\nexit\n");
        std::ostringstream terminalOutput;
        std::ostringstream terminalErrors;
        orbit::terminal::run(commands, terminalOutput, terminalErrors);
        const std::string output = terminalOutput.str();
        assert(output.find((appDir).string()) != std::string::npos);
        assert(output.find("0\n") != std::string::npos);
        assert(output.find(root.string()) != std::string::npos);
        assert(terminalErrors.str().empty());
        assert(fs::current_path() == root);
        fs::current_path(original);
        fs::remove_all(root, ec);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let source = og3d_asset.Create(); "
            "og3d_asset.AddVertex(source, 0, 0, 0); og3d_asset.AddVertex(source, 1, 0, 0); "
            "og3d_asset.AddVertex(source, 0, 1, 0); og3d_asset.AddTriangle(source, 0, 1, 2); "
            "let copy = og3d_asset.Clone(source); og3d_asset.SetVertex(copy, 1, 2, 0, 0); "
            "print(og3d_asset.VertexCount(source), og3d_asset.TriangleCount(source)); "
            "print(og3d_asset.VertexCount(copy), og3d_asset.TriangleCount(copy)); "
            "og3d_asset.Clear(copy); print(og3d_asset.VertexCount(copy), og3d_asset.TriangleCount(copy)); "
            "og3d_asset.Unload(copy); og3d_asset.Unload(source); return 0; }", failed);
        assert(!failed);
        assert(output == "3 1\n3 1\n0 0\n");
    }
    {
        // REV5: UTF-8-aware strings and expanded collection helpers.
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { "
            "let text: string = \"Привет\"; "
            "print(len(text), reverse(text), substring(text, 1, 3), char_at(text, 0), index_of(text, \"вет\")); "
            "let parts: array = split(\"alpha,,beta,\", \",\"); "
            "print(len(parts), join(parts, \"|\")); "
            "let left: array = [1, 2]; let right: array = [3, 4]; "
            "let combined: array = array_concat(left, right); "
            "let middle: array = array_slice(combined, 1, 3); "
            "print(join(reverse(combined), \"-\"), join(middle, \"+\")); "
            "print(pad_left(\"ёж\", 4, \"я\")); return 0; }", failed);
        assert(!failed);
        assert(output == "6 тевирП рив П 3\n4 alpha||beta|\n4-3-2-1 2+3\nяяёж\n");
    }
    {
        // REV6: UTF-8-aware case conversion, trimming, reverse search and character classes.
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { "
            "let source: string = \"абаба\"; "
            "print(last_index_of(source, \"ба\"), last_index_of(source, \"\")); "
            "print(last_index_of([1, 2, 1, 3], 1)); "
            "print(trim_start(\"  orbit  \"), trim_end(\"  orbit  \")); "
            "print(upper(\"прИвЕт ёж\")); print(lower(\"ПРИВЕТ ЁЖ\")); "
            "print(is_alpha(\"Привет\"), is_digit(\"١٢٣\"), is_alnum(\"OL42\")); "
            "print(is_ascii(\"orbit42\"), is_ascii(\"Привет\"), is_whitespace(\" \")); "
            "print(trim(\"  hello  \")); return 0; }", failed);
        assert(!failed);
        assert(output == "3 5\n2\norbit     orbit\nПРИВЕТ ЁЖ\nпривет ёж\ntrue true true\ntrue false true\nhello\n");
    }
    assert(semanticFails("fn main() -> int { let x: string = trim_start(); return 0; }"));
    assert(semanticFails("fn main() -> int { let x: int = last_index_of(\"abc\"); return 0; }"));
    assert(semanticFails("fn main() -> int { let x: string = substring(\"abc\", 0); return 0; }"));
    assert(semanticFails("fn main() -> int { let x: array = reverse(\"text\"); return 0; }"));
    assert(semanticFails("fn main() -> int { let x: string = reverse([1, 2]); return 0; }"));
    {
        bool failed = false;
        (void)runProgram(
            "fn main() -> int { "
            "assert(abs(sin(0)) < 0.000001, \"sin(0)\"); "
            "assert(abs(cos(0) - 1) < 0.000001, \"cos(0)\"); "
            "assert(abs(degrees(3.141592653589793) - 180) < 0.000001, \"degrees\"); "
            "assert(abs(atan2(1, 0) - 1.5707963267948966) < 0.000001, \"atan2\"); "
            "assert(hypot(3, 4) == 5, \"hypot\"); "
            "assert(log(1) == 0 && log10(1) == 0 && exp(0) == 1, \"log-exp\"); "
            "assert(is_nan(pow(-1, 0.5)) && is_infinite(pow(0, -1)), \"numeric predicates\"); "
            "return 0; }", failed);
        assert(!failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: float = log(0); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: array = split(\"a,b\", \"\"); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: string = char_at(\"abc\", 3); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: array = array_slice([1, 2], 1, 3); return 0; }", failed);
        assert(failed);
    }
    {
        // REV4: profiler counters, resource estimates and array capacity controls.
        bool failed = false;
        const auto output = runProgram(
            "fn leaf() -> int { return 5; } "
            "fn main() -> int { "
            "var values: array = array(); "
            "let reserved: int = array_reserve(values, 32); "
            "print(reserved >= 32, array_capacity(values) >= 32); "
            "push(values, 7); push(values, 8); "
            "let compacted: int = array_shrink_to_fit(values); "
            "print(array_capacity(values) >= len(values), len(values)); "
            "var sum: int = 0; "
            "for (var i: int = 0; i < 3; i += 1) { sum += leaf(); } "
            "print(sum, orbit.profiler.function_calls(), orbit.profiler.loop_iterations(), orbit.profiler.max_call_depth()); "
            "print(orbit.resources.estimated_bytes() > 0); "
            "orbit.profiler.report(); return 0; }", failed);
        assert(!failed);
        assert(output.find("true true\n") != std::string::npos);
        assert(output.find("true 2\n") != std::string::npos);
        assert(output.find("15 4 3 2\n") != std::string::npos);
        assert(output.find("ORBIT PROFILER 0.1\n") != std::string::npos);
        assert(output.find("estimated_memory_bytes:") != std::string::npos);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let mesh: int = og3d_asset.Create(); "
            "og3d_asset.AddVertex(mesh, 0, 0, 0); og3d_asset.AddVertex(mesh, 1, 0, 0); "
            "og3d_asset.AddVertex(mesh, 0, 1, 0); og3d_asset.AddTriangle(mesh, 0, 1, 2); "
            "let instance: int = og3d_asset.Spawn(mesh, 0, 0, 4); "
            "print(orbit.resources.asset_count(), orbit.resources.instance_count(), "
            "orbit.resources.vertex_count(), orbit.resources.triangle_count()); "
            "print(orbit.resources.estimated_bytes() > 0); "
            "let warning_set: bool = orbit.resources.set_warning_limit(1); "
            "print(warning_set, orbit.resources.warning_limit(), orbit.resources.warning_exceeded()); "
            "orbit.resources.set_warning_limit(0); print(orbit.resources.warning_exceeded()); "
            "og3d_asset.Remove(instance); og3d_asset.Unload(mesh); "
            "print(orbit.resources.asset_count(), orbit.resources.instance_count()); return 0; }", failed);
        assert(!failed);
        assert(output.find("1 1 3 1\n") != std::string::npos);
        assert(output.find("true\n") != std::string::npos);
        assert(output.find("true 1 true\n") != std::string::npos);
        assert(output.find("false\n") != std::string::npos);
        assert(output.find("0 0\n") != std::string::npos);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { "
            "let values: array = [2, 4, 6, 8]; var total: int = 0; "
            "for (value in values) { total += value; } "
            "print(total); return 0; }", failed);
        assert(!failed);
        assert(output == "20\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let text: string = \"AБ🙂Z\"; "
            "for (ch in text) { print(ch); } return 0; }", failed);
        assert(!failed);
        assert(output == "A\nБ\n🙂\nZ\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let values: array = [1, 2, 3, 4, 5]; "
            "var total: int = 0; for (value in values) { "
            "if (value == 2) { continue; } if (value == 5) { break; } total += value; } "
            "print(total); return 0; }", failed);
        assert(!failed);
        assert(output == "8\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let outer: int = 99; var total: int = 0; "
            "for (outer in [1, 2, 3]) { total += outer; } "
            "print(total, outer); return 0; }", failed);
        assert(!failed);
        assert(output == "6 99\n");
    }
    assert(semanticFails("fn main() -> int { let values: array = [1, 2]; for (value in values) { value = 3; } return 0; }"));
    assert(semanticFails("fn main() -> int { for (value in 123) { print(value); } return 0; }"));
    assert(semanticFails("fn main() -> int { let values: array = [1, 2]; for (value in values) { } print(value); return 0; }"));
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let code: int = 20; match (code) { "
            "10 => { print(\"ten\"); } 20 => { print(\"twenty\"); } "
            "_ => { print(\"other\"); } } return 0; }", failed);
        assert(!failed);
        assert(output == "twenty\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let cmdName: string = \"build\"; "
            "match (cmdName) { \"run\" => { print(1); } "
            "\"build\" => { print(2); } _ => { print(3); } } return 0; }", failed);
        assert(!failed);
        assert(output == "2\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let code: int = 99; match (code) { "
            "1 => { print(1); } 2 => { print(2); } } return 0; }", failed);
        assert(!failed);
        assert(output.empty());
    }
    assert(semanticFails("fn main() -> int { let code: int = 1; match (code) { 1 => { } 1 => { } } return 0; }"));
    assert(semanticFails("fn main() -> int { let code: int = 1; match (code) { _ => { } 1 => { } } return 0; }"));
    assert(semanticFails("fn main() -> int { let code: int = 1; match (code) { 1.5 => { } } return 0; }"));
    assert(semanticFails("fn main() -> int { let code: int = 1; match (code) { \"one\" => { } } return 0; }"));
    assert(semanticFails("fn main() -> int { let code: float = 1.5; match (code) { 1 => { } } return 0; }"));
    assert(semanticFails("fn main() -> int { match (1) { 1 => { let hidden: int = 7; } } print(hidden); return 0; }"));
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { var total: int = 0; "
            "for (var i: int = 0; i < 5; i += 1) { match (i) { "
            "1 => { continue; } 3 => { break; } _ => { total += i; } } } "
            "print(total); return 0; }", failed);
        assert(!failed);
        assert(output == "2\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { match (2) { 2 => { match (\"nested\") { "
            "\"nested\" => { print(\"nested match\"); } } } } return 0; }", failed);
        assert(!failed);
        assert(output == "nested match\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let code: int = -5; match (code) { "
            "-5 => { print(\"negative\"); } _ => { print(\"other\"); } } return 0; }", failed);
        assert(!failed);
        assert(output == "negative\n");
    }

    assert(semanticFails("fn main() -> int { orbit.profiler.report(1); return 0; }"));
    assert(semanticFails("fn main() -> int { orbit.resources.set_warning_limit(); return 0; }"));
    assert(semanticFails("fn main() -> int { var a: array = array(); array_reserve(a); return 0; }"));
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { var a: array = array(); array_reserve(a, 1.5); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { var a: array = array(); push(a, a); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: int = 9223372036854775807 + 1; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: int = (-9223372036854775807 - 1) / -1; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: int = 9223372036854775807 * 2; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let x: int = -(-9223372036854775807 - 1); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { var a: array = [10]; print(a[0.5]); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let mesh: int = og3d_asset.Create(); og3d_asset.SetColor(mesh, 2147483648, 0, 0); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { var a: array = [0]; a[0] = a; return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { var a: array = array(); var b: array = array(); push(a, b); push(b, a); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { var values: array = [8, 2, 5, 2]; let sorted: array = array_sort(values); "
            "print(join(sorted, \",\")); print(join(values, \",\")); print(array_find(values, 5)); "
            "print(array_find(values, 99)); return 0; }", failed);
        assert(!failed);
        assert(output == "2,2,5,8\n8,2,5,2\n2\n-1\n");
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn main() -> int { let words: array = [\"pear\", \"apple\", \"orange\"]; "
            "print(join(array_sort(words), \",\")); return 0; }", failed);
        assert(!failed);
        assert(output == "apple,orange,pear\n");
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let values: array = [1, \"two\"]; let sorted: array = array_sort(values); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        const auto output = runProgram(
            "fn double_value(value: int) -> int { return value * 2; } "
            "fn keep_even(value: int) -> bool { return value % 2 == 0; } "
            "fn main() -> int { let values: array = [1, 2, 3, 4]; "
            "print(join(array_map(values, \"double_value\"), \",\")); "
            "print(join(array_filter(values, \"keep_even\"), \",\")); return 0; }", failed);
        assert(!failed);
        assert(output == "2,4,6,8\n2,4\n");
    }
    {
        bool failed = false;
        (void)runProgram("fn bad_callback(a: int, b: int) -> int { return a + b; } fn main() -> int { let values: array = [1]; let out: array = array_map(values, \"bad_callback\"); return 0; }", failed);
        assert(failed);
    }
    {
        bool failed = false;
        (void)runProgram("fn main() -> int { let values: array = [1]; let out: array = array_filter(values, \"missing_callback\"); return 0; }", failed);
        assert(failed);
    }
    {
        assert(!semanticFails("fn take_int(value: int) {} fn main() -> int { let values: array = [3, 1, 2]; take_int(get(array_sort(values), 0)); return 0; }"));
    }
    {
        assert(!semanticFails("fn take_int(value: int) {} fn main() -> int { let values: array = [3, 1, 2]; take_int(array_find(values, 2)); return 0; }"));
        assert(semanticFails("fn take_string(value: string) {} fn main() -> int { let values: array = [3, 1, 2]; take_string(array_find(values, 2)); return 0; }"));
    }
    return 0;
}
