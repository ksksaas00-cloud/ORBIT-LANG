# ORBIT IR — AST lowering preparation

This document records the AST-to-IR design contract. REV12 did not lower source programs into IR. REV13 implements the first deliberately limited lowering pass while retaining the active interpreter pipeline; the restrictions below remain relevant to future expansion.

## Current prerequisites

- The public AST added in REV10 is token-backed and intentionally compact. It identifies top-level declarations and structural ranges, but it is not yet a fully typed expression tree.
- The semantic analyzer currently validates source tokens and maintains its own symbol/type information. That information is not yet exposed as a stable typed-AST interface.
- IR 0.1 provides typed values, instructions, basic blocks, a builder, a verifier, and a text dump. It has no PHI instruction, full function-signature table, or ownership model.

REV13 uses the public AST's validated token ranges as a transitional lowering boundary. This enables a narrow, explicit subset but does not replace the need for a richer typed expression/statement AST and a stable semantic annotation interface before broad language coverage is attempted.

## Proposed lowering boundary

1. Lexer and parser produce a complete syntax tree with source locations.
2. Semantic analysis validates declarations, resolves names, and attaches canonical types and symbol references.
3. Lowering consumes only a semantically valid tree. It must not repeat name resolution or guess types from token spelling.
4. The lowering pass emits one IR function per source function and preserves source locations on emitted instructions.
5. The IR verifier runs immediately after lowering. Invalid IR is a compiler error, not something the backend should repair silently.
6. The existing interpreter remains available until the new path has parity tests for the supported language subset.

## Initial type mapping proposal

| ORBIT source type | Initial IR type |
|---|---|
| `int` | `i64` |
| `float` | `f64` |
| `bool` | `bool` |
| `string` | `string` |
| typed array | `array<element-type>` |
| structure | named `struct` |
| enumeration | named `enum` |

The mapping must be confirmed against the actual semantic type representation before implementation. Unknown or heterogeneous values must not be silently narrowed; use an explicit `any` representation only where the language semantics require it.

## Control-flow rules

- The first block in each IR function is the entry block.
- Every basic block must end in exactly one terminator.
- `if`, loops, and `match` lower to explicit basic blocks and branch instructions.
- A value produced in one block may be read in another only if the definition dominates the use under IR 0.1 rules.
- Since IR 0.1 has no PHI instruction, mutable values crossing branch merges must initially use an explicitly designed memory-slot strategy, or lowering must wait until a merge-value instruction is designed. Do not invent implicit cross-branch values.

## Compatibility and validation gates

Before enabling AST-to-IR as an execution path:

- preserve the current `run` interpreter path as a fallback;
- compare interpreter and IR results for arithmetic, calls, scopes, loops, arrays, structures, enums, and error cases;
- test source locations and diagnostics through lowering;
- validate module imports and dependency order;
- add negative tests for unsupported constructs rather than emitting partial or misleading IR.

Only after the supported subset passes parity and regression tests should the IR path become selectable from the CLI. Native code generation is a later, separate milestone.


## REV13 implementation status

REV13 adds `AstToIRLowering`, module-wide signature collection, scalar function
calls, string constants, unary logical negation, mutable local storage via
`alloca`/`load`/`store`, assignments, `if`/`else`, `while`, infinite `loop`,
C-style `for`, `break`/`continue`, integer/string `match`, short-circuit `&&` / `||`,
and verified returns. The verifier checks calls, pointer-backed storage, CFG
terminators, value definitions/dominance, and unique block identities/names.
The remaining lowering gaps are for-in iteration, aggregate values (arrays,
structures, enums), indexing/field access, richer match patterns, typed AST
annotations, IR execution, and native code generation. The CLI exposes the
result through `orbitc ir`; `orbitc run` remains interpreter-based.
