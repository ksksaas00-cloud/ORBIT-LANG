# ORBIT LANG 0.7.13-dev REV3 — Verification

## Change under test

REV3 hardens `orbit::ir::verify` against unresolved named aggregate types. The verifier now checks:

- struct field types;
- function return and parameter types;
- instruction result types;
- named struct/enum references nested inside array and pointer type encodings.

The verifier collects all declared struct and enum names before validating fields, so legal forward declarations and recursive references are not rejected merely because of declaration order.

Regression cases cover an unknown struct parameter, an unknown enum field type, an unknown aggregate nested through multiple array levels, and valid forward declarations with nested arrays and pointer-to-struct types.

The module loader is also tested for reuse: after a successful load, a failed load of a missing file must leave the caller-provided token vector empty rather than exposing stale tokens from the earlier module.

## Automated results

| Configuration | Toolchain | Result |
|---|---|---:|
| Debug | GCC 14.2.0 | 8/8 CTest passed |
| Release | GCC 14.2.0 | 8/8 CTest passed |
| ASan + UBSan | Clang 17.0.0 | 8/8 CTest passed |
| Warning build | GCC 14.2.0, `-Wall -Wextra -Wpedantic` | Build passed without diagnostics |
| Lexer/parser/semantic fuzz | Clang 17.0.0 libFuzzer | 100,000 runs completed; no crash or timeout |

The fuzz run used the existing 667-file seed corpus, `-max_len=4096`, `-timeout=2`, and `-rss_limit_mb=512`. The run completed at approximately 381 MiB reported RSS. Fuzzer-generated corpus additions were removed after the run; the release archive retains the original seed corpus.

## Limits of this verification

- `ORBIT_BUILD_FULL_RUNTIME=OFF` was used for compiler-core test builds. This does not verify the SDL3-linked full executable or GUI startup.
- Windows UCRT64 / MinGW was not available in this environment and still requires a target-machine build and CTest run.
- Fuzzing exercised lexer, parser and semantic analysis, not runtime execution or IR verification.
- Passing these tests is evidence for the tested cases, not proof that every defect has been eliminated.
