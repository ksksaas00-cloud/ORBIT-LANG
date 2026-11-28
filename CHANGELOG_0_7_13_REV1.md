# ORBIT LANG 0.7.13-dev — REV1

## Stabilization and parser recovery

- Started the 0.7.13 stabilization line from the inspected REV14.2 source archive.
- Fixed parser recovery stalls inside `struct` and `enum` declarations. When statement-level synchronization stops at a token that cannot begin a type member, the declaration parser now advances rather than reporting the same error indefinitely.
- Added progress guards to malformed structure fields, enum variants, and malformed match-arm bodies.
- Added regression tests for malformed struct/enum declarations and bounded diagnostic counts.
- Updated active compiler, terminal, CMake project, runtime user-agent, Studio status, and README version identifiers to `0.7.13-dev REV1` (historical 0.7.12 changelogs remain unchanged).
- Made IR lowering diagnostics version-neutral so they do not become stale on the next revision.

## Verification in the development container

- Debug compiler-core build (`ORBIT_BUILD_FULL_RUNTIME=OFF`): passed.
- CTest compiler-core suite: 8/8 passed.
- Clang libFuzzer lexer/parser/semantic target: 100,000 mutation runs completed after the recovery fix, with a 512 MiB RSS limit and no crash or timeout.
- Full SDL3-linked executable and Windows UCRT64 build are not claimed by this verification; they remain target-machine checks.

## Scope

REV1 is a stabilization step, not a completed 0.7.13 release. Further audits of runtime semantics, type checking, module loading, IR lowering/verifier/optimizer, and cross-platform behavior remain in progress.
