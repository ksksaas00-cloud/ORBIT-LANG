# ORBIT LANG 0.7.13-dev — REV3

## IR verifier hardening

- Reject unresolved named struct and enum types in aggregate field definitions.
- Validate named aggregate types in function return types, parameters and instruction result types.
- Recursively validate named aggregate references encoded in array and pointer element types.
- Clear `ModuleLoader::load` output before every attempt so a failed second load cannot expose tokens from a previous successful module.
- Preserve valid forward references by collecting all module type declarations before validating field types.
- Added regressions for unknown struct parameter types, unknown enum field types, and valid forward declarations with nested aggregate/array types.
- Updated active CLI, Terminal, Studio and README revision labels to REV3.

## Verification

- GCC 14.2.0 Debug compiler-core build: CTest 8/8 passed.
- GCC 14.2.0 Release compiler-core build: CTest 8/8 passed (test assertions remain enabled).
- Clang 17.0.0 AddressSanitizer + UndefinedBehaviorSanitizer build: CTest 8/8 passed.
- GCC warning build with `-Wall -Wextra -Wpedantic`: passed without diagnostics.
- Clang libFuzzer: 100,000 lexer/parser/semantic runs completed without crash or timeout under a 512 MiB RSS limit (reported peak approximately 381 MiB).
- The full SDL3-linked executable and Windows UCRT64 build remain unverified in this environment.
- Full details and limits: `docs/REV3_VERIFICATION.md`.

## Scope

REV3 hardens IR verification. It does not introduce IR 0.4, SSA/PHI, FFI, math intrinsics, new runtime built-ins, IR execution, or native code generation.
