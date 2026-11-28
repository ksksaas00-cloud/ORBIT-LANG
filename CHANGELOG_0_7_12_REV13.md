# ORBIT LANG 0.7.12 — REV13

## AST-to-IR foundation

- Added `orbit::ir::AstToIRLowering` as the first explicit AST-to-IR boundary.
- Added checked lowering for typed scalar function signatures, locals, literals,
  arithmetic, comparisons, unary operators, `if`/`else`, `while`, infinite `loop`,
  C-style `for`, `break`, `continue`, `match`, and returns.
- Added module-wide function signature collection and checked calls, including
  forward calls, nested calls, and standalone `void` calls.
- Added string literal decoding and string concatenation.
- Added short-circuit `&&` and `||` lowering through explicit CFG blocks, preserving
  conditional evaluation of the right-hand side.
- Added integer/string `match` lowering with literal arms and `_` default.
- Added unique basic-block naming in the IR builder.
- Added mutable local storage with `alloca`, `load`, and `store` IR operations;
  added assignment, compound numeric assignment, and string `+=`.
- Strengthened IR verification for storage pointer element types and function
  call targets, argument counts/types, and return/result types.
- Added the `orbitc ir <file>` inspection command. The existing `orbitc run`
  interpreter path remains unchanged and remains the default execution path.
- Added SDL-independent regression tests for successful lowering and explicit
  failure cases.

## Scope notes

REV13 does not yet lower `for-in` iteration, arrays, structures, enums, or
field/index access. Match patterns are currently integer/string literals plus
`_`; ranges, enum patterns, and destructuring are not supported. The public
AST still uses source token ranges for statements and expressions; a fully typed
expression AST and semantic annotations remain follow-up compiler work. There
is no IR execution engine or native backend in this revision.

## Backend preparation

- Added `docs/ORBIT_BACKEND_ARCHITECTURE_REV13.md` as the backend design contract: compiler-stage boundaries, target policy, ABI requirements, code-generation pass order, object/link separation, diagnostics, and milestones through native executable generation.
- This is architecture documentation only. REV13 does not emit machine code, object files, or native executables.

## Versioning

Language version remains **0.7.12**. This is revision **REV13**.
