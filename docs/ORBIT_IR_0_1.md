# ORBIT IR 0.1 — core data model

ORBIT IR 0.1 introduces an independent, backend-neutral intermediate representation. It does not replace the current token-based interpreter and does not claim to generate native machine code.

## C++ API

Public declarations are in `include/orbit/ir/ir.hpp`; implementation is in `src/ir/ir.cpp`.

- `Module` owns functions.
- `Function` owns a return type, parameters, and basic blocks.
- `BasicBlock` owns an ordered instruction list and has a stable block ID within its function.
- `Instruction` stores an opcode, optional result, typed operands, branch targets, optional symbol, and source location.
- `ValueRef` references a value ID; `Constant` carries an explicit type and a scalar/string payload.
- `Builder` creates functions, blocks, values, and instructions.
- `verify()` checks structural invariants and returns structured `VerificationError` records.
- `dump()` emits a deterministic, human-readable textual representation.

## Initial type set

`void`, `bool`, `i64`, `f64`, `string`, `array`, named `struct`, named `enum`, named `ptr`, and `any`.

## Initial instruction families

Constants; arithmetic; comparisons; load/store; calls; array creation/access/update; struct creation/field access; unconditional and conditional branches; return.

## Verifier guarantees and limits

The verifier checks duplicate function/block/value IDs and block names, empty functions/blocks, missing terminators, instructions after terminators, undefined references, same-block use-before-definition, cross-block dominance, branch targets, illegal branch targets on ordinary instructions, operand counts, literal constant payloads, arithmetic/comparison types, boolean branch conditions, and return-type compatibility. The REV13 verifier also checks `alloca`/`load`/`store` pointer element types and derives module-wide call signatures to validate callee existence, argument counts/types, and result types.

The first block in a function is its entry block. Because IR 0.1 has no PHI instruction, a value defined in another block may be used only when its defining block dominates the use block. Uses in unreachable blocks cannot rely on values defined in other blocks. This is intentionally conservative until the IR gains an explicit merge-value mechanism.

IR 0.1 does not yet perform lifetime/ownership analysis, alias analysis, or type-layout validation for aggregate fields. The REV13 lowering currently uses `Alloca` as an abstract local-storage slot; a backend must define its concrete frame/lifetime behavior. The current `Builder` is a construction API. Its generated value and block IDs are local to each function.

## Integration status

REV13 adds a transitional token-range AST-to-IR lowering pass for a documented scalar/function/control-flow subset. The existing parser, semantic analyzer, module loader, and interpreter remain the active source execution pipeline. IR execution and native code generation are not implemented. This separation keeps the established `run` path unchanged while the new IR model and lowering subset are validated independently.
