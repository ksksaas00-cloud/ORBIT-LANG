# ORBIT LANG 0.7.12 — REV14

REV14 starts the IR stabilization and optimization stage while preserving the
0.7.12 language version and existing interpreter/runtime behavior.

## ORBIT IR 0.2 / Optimizer 0.1

- Added a transactional optimizer API with input/output IR verification.
- Added safe constant folding for supported integer and floating-point
  arithmetic, comparisons, boolean negation, and string operations.
- Integer overflow and undefined division cases are not folded.
- Added constant conditional-branch simplification.
- Added conservative dead pure-instruction elimination.
- Added dedicated optimizer regression tests.

## ORBIT TERMINAL 0.4

- Added `compiler version` and `compiler targets`.
- Added `compiler ir <file>` to build and print verified IR from the shell.
- Added `compiler optimize <file>` to optimize and print IR with a pass summary.
- Existing `run`, `check`, filesystem, app, and editor commands are retained.

## Explicit non-goals in this revision

- No native machine-code generation, object-file writer, or linker.
- No `orbitc build ... -o ...` command yet.
- No IR interpreter; `run` continues to use the existing language interpreter.
- No claim of complete bug elimination; fixes are made alongside regression tests.

Language version remains **0.7.12**. Revision: **REV14**.
