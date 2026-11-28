# REV12 verification record

## Scope

REV12 is a stability and IR-preparation revision on the ORBIT LANG `0.7.12-dev` line. No language grammar or interpreter behavior is intentionally changed.

## Checks performed in the development environment

- Configured a true SDL-free build with `-DORBIT_BUILD_FULL_RUNTIME=OFF`; CMake did not search for or fetch SDL3.
- Built all targets in that core-only configuration and ran the complete configured CTest suite: 5/5 passed.
- Built and ran the five SDL-independent test targets:
  - `orbit_rev10_tests`
  - `orbit_app_engine_tests`
  - `orbit_asset_engine_tests`
  - `orbit_ir_tests`
  - `orbit_input_state_tests`
- IR tests include valid cross-block use of a value defined in the entry block, rejection of a value defined on only one side of a branch and used after the merge, rejection of non-literal `const` operands, rejection of branch targets on ordinary instructions, and `Builder` value-ID exhaustion handling.
- The IR test and REV10 AST/parser regression test passed AddressSanitizer and UndefinedBehaviorSanitizer runs.
- The existing 667-file lexer/parser fuzz corpus was replayed through Lexer, Parser, SemanticAnalyzer (for syntactically valid input), and AstBuilder under AddressSanitizer/UndefinedBehaviorSanitizer without a reported sanitizer failure.
- ORBIT STUDIO 0.2 and representative examples (`hello`, module demo, `for-in`, `match`, typed array access, and UI demo) passed module loading, parsing, and semantic analysis.
- SDL-independent C++ translation units (including lexer, parser, AST, formatter, diagnostics, module loader, IR, semantic analyzer, runtime, asset/app engines, terminal, and CLI) compiled with C++20 and `-Wall -Wextra -Wpedantic`. `src/graphics.cpp` was not compiled because SDL3 headers/libraries were unavailable.

## Environment limitations

The full SDL-linked application was not rebuilt in this environment because SDL3 headers/libraries were unavailable. The previous REV11 GUI smoke test was performed by the user on Windows 11 / MSYS2 UCRT64; REV12 keeps the Studio source and GUI APIs unchanged apart from the displayed revision label. The new SDL-free configuration validates the independent compiler and engine test targets, not the full GUI executable.

A full build and GUI smoke test should still be run on the user's Windows 11 / MSYS2 UCRT64 setup. The complete CTest suite, including SDL-linked `orbit_tests`, should be run there after building the project with a real SDL3 package.

## IR limitations retained intentionally

- No AST-to-IR lowering or IR execution.
- No PHI/merge-value instruction; cross-block values are therefore restricted by dominance.
- No ownership/lifetime or alias analysis.
- No complete call-signature or aggregate field-layout verification.
- No native code generation.
