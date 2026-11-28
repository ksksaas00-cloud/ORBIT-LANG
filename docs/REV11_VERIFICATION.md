# REV11 verification record

## Verified in the development environment

- CMake generation completed with a minimal placeholder SDL3 package target used only to configure the project; only the five SDL-independent test targets were built. No SDL-dependent target was compiled or linked.
- `orbit_rev10_tests`: passed.
- `orbit_app_engine_tests`: passed.
- `orbit_asset_engine_tests`: passed.
- `orbit_ir_tests`: passed.
- `orbit_input_state_tests`: passed.
- The REV10 parser/AST test and the new IR test were also run with AddressSanitizer and UndefinedBehaviorSanitizer: passed.
- The existing 667-file lexer/parser fuzz corpus was replayed through Lexer, Parser, SemanticAnalyzer (for syntactically valid inputs), and AstBuilder under AddressSanitizer/UndefinedBehaviorSanitizer: completed without a reported sanitizer failure.
- The ORBIT STUDIO 0.2 source passed the current Lexer, Parser, and SemanticAnalyzer. Representative existing examples (hello, module demo, for-in, match, typed-get, and UI demo) also passed.
- All SDL-independent C++ translation units, including the changed runtime, semantic analyzer, CLI, and terminal sources, compiled with C++20 and `-Wall -Wextra -Wpedantic`.

## Not verified here

The full `orbitc` executable and SDL graphics translation unit were not built or launched in this environment because SDL3 headers/libraries were unavailable. A normal CMake configure that attempted to fetch SDL3 timed out. Therefore the new SDL text-event integration and the visible ORBIT STUDIO window still require a full build and GUI smoke test on the target Windows 11 / MSYS2 UCRT64 setup.

The five passing CTest targets are the SDL-independent subset, not the complete project test suite. IR 0.1 is a data model/builder/verifier/dump only: AST lowering, dominance/lifetime analysis, IR execution, and native code generation remain future stages.
