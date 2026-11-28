# ORBIT LANG 0.7.13 — Stabilization Audit

## Audit baseline

The audit starts from the inspected `ORBIT_LANG_0_7_12_REV14_2.zip` source tree. The 0.7.12 line remains the historical baseline; 0.7.13 is a new stabilization line. Internal `REV` labels track development checkpoints and are not separate language versions.

## Confirmed issue fixed in REV1

The parser's `synchronizeStatement()` intentionally stops at statement-start tokens so the statement parser can process them. `structDeclaration()` and `enumDeclaration()` also used this synchronization routine, but their member loops cannot process statement starts. In malformed declarations, synchronization could therefore return without advancing the token cursor, causing an unbounded diagnostic loop and memory growth.

REV1 adds explicit cursor-progress checks to malformed struct fields, enum variants, and match-arm body recovery. Regression cases cover malformed struct/enum declarations.

## REV2 findings and changes

- Active compiler, Terminal and Studio labels now report `0.7.13-dev REV2`.
- Terminal banner and `version` output now report `ORBIT LANG CORE 0.7.13`, matching the active stabilization line rather than the previous 0.7.12 core label.
- Added an interpreter regression that mutates a struct field and returns an enum value from a function; the output must retain the updated field value and enum identity.
- Added an optimizer regression that verifies `field.set` survives optimization. Aggregate mutation is side-effecting and must not be discarded as dead pure work.
- No IR format or language grammar expansion was introduced. These tests establish guardrails before the planned IR 0.4 work.

## Verification

- Debug compiler-core build with SDL-dependent runtime disabled.
- 8/8 compiler-core CTest targets pass after the REV2 changes.
- Clang libFuzzer target runs lexer, parser, and semantic analysis. A 100,000-run mutation campaign completed after the fix under a 512 MiB RSS limit.

## Remaining audit areas

- Runtime/interpreter behavior and error handling.
- Semantic analyzer consistency with runtime type rules.
- Lexer UTF-8, escapes, numeric boundaries, and malformed input.
- Module loader path normalization, cycles, and diagnostics.
- IR lowering coverage and correctness against interpreter behavior.
- IR verifier invariants, optimizer side effects, and overflow behavior.
- Windows UCRT64 and SDL3-linked integration build.

Passing current tests does not imply these areas are fully audited. Each confirmed issue will receive a regression test before being marked fixed.


## REV3 findings and changes

- The IR verifier previously accepted unresolved named aggregate types in struct fields and function parameter types. Such a module could pass verification despite referring to a struct or enum absent from the module type table.
- Added named-type validation for struct and enum types in aggregate fields, function return and parameter types, and instruction result types. Nested `array<...>` and `ptr<...>` encodings are checked recursively when they contain named aggregate types.
- Type names are collected before field validation, so forward references between valid declarations remain supported.
- Added regression tests for missing struct parameters, missing enum field types, nested unknown aggregate array types, and valid forward declarations including nested arrays and pointer-to-struct types.
- A second confirmed issue was found in `ModuleLoader::load`: a failed load did not clear the caller-provided output vector, so tokens from an earlier successful load could remain visible. The loader now clears `outTokens` before starting; a success-then-failure regression verifies the output is empty.
- GCC 14.2.0 Debug and Release compiler-core builds: CTest 8/8 pass in each configuration.
- Clang 17.0.0 ASan+UBSan build: CTest 8/8 pass.
- GCC warning build with `-Wall -Wextra -Wpedantic`: no diagnostics.
- Clang libFuzzer: 100,000 lexer/parser/semantic runs completed without crash or timeout; reported peak RSS approximately 381 MiB under the 512 MiB limit.
- Full SDL3-linked and Windows UCRT64 builds remain target-environment checks. See `docs/REV3_VERIFICATION.md` for exact scope.

This is a verifier-hardening change only. It does not add PHI/SSA, external calls, math intrinsics, new runtime built-ins, IR execution, or native code generation; those remain planned for 0.7.14 and 0.7.15 as previously agreed.
