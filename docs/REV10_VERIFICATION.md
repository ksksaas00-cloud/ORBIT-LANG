# REV10 verification record

Checks performed in the development container:

- Compiled the changed non-SDL C++ translation units with GCC 14.2, C++20, `-Wall -Wextra -Wpedantic`.
- Built and ran `tests/rev10_tests.cpp`; AST construction/JSON output, formatter/comment retention, diagnostics JSON escaping and nested `stdlib/` module resolution passed.
- Rebuilt and ran the REV10 tests under AddressSanitizer and UndefinedBehaviorSanitizer; no sanitizer findings.
- Built and ran the existing SDL-independent APP ENGINE and ASSET ENGINE test executables; both passed.
- Ran the existing lexer/parser/semantic libFuzzer target for 12,000 inputs (maximum 4,096 bytes) under ASan/UBSan; no crash or sanitizer finding.
- Loaded and syntax/semantically checked `examples/ui_demo.orb` with its `import ui;` module graph.
- Checked 35 `.orb` files under `examples/` and `apps/`; 34 passed. The sole failure was `examples/semantic_errors.orb`, an intentional negative-test fixture containing type mismatch, duplicate declaration, immutable assignment and unknown identifier errors.
- Checked formatter output for idempotence on the module demo and UI demo.
- Parsed serialized AST output with Python's JSON parser.

## Environment limitation

A normal CMake configure did not complete because this container could not finish the pinned SDL3 FetchContent step before timeout. Therefore the SDL3-linked `orbitc` executable, `og_window.text` integration and real window/widget rendering have not been built or visually tested here. Run the normal MSYS2 UCRT64 CMake build and `ctest` on the target machine before treating the full graphics/UI backend as verified.
