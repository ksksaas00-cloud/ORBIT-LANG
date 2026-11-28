# ORBIT LANG 0.7.13-dev — REV2

## Stabilization and IR preparation

- Aligned active compiler, ORBIT TERMINAL and ORBIT STUDIO revision labels to `0.7.13-dev REV2`.
- Updated the Terminal banner and `version` command to report ORBIT LANG CORE `0.7.13` consistently.
- Added interpreter regression coverage for mutable structure fields and enum values returned from functions.
- Added an IR optimizer regression proving that `field.set` is retained as a side effect.
- Kept the language grammar and IR representation unchanged; this revision prepares regression guardrails for the planned IR 0.4 redesign in 0.7.14.

## Verification in the development container

- GCC Debug compiler-core build (`ORBIT_BUILD_FULL_RUNTIME=OFF`): passed.
- CTest compiler-core suite: 8/8 passed in Debug and Release.
- Clang AddressSanitizer + UndefinedBehaviorSanitizer: 8/8 CTest targets passed.
- Clang libFuzzer: 100,000 lexer/parser/semantic mutations completed under a 512 MiB RSS limit without a crash or timeout.
- The full SDL3-linked executable and Windows UCRT64 build still require verification on the target environment.

## Scope

REV2 is an intermediate stabilization checkpoint. It does not claim complete bug elimination, full IR lowering coverage, IR execution, or native code generation.
