# ORBIT LANG 0.7.12-dev — REV14.1 language feature update

REV14.1 is an additive language/compiler update on top of REV14. It keeps the
language version at 0.7.12 and does not change the native-backend status.

## Interpreter regression coverage

The SDL-independent language feature test target executes programs covering:

- homogeneous and nested array literals;
- array mutation and utility operations already implemented by the runtime;
- `for (item in array)` iteration;
- `for (character in string)` iteration, including UTF-8 code points;
- nested `struct` values, field reads/writes, and enum variants.

These tests exercise Lexer → Parser → Semantic Analyzer → Interpreter.

## Array support added to AST-to-IR lowering

- Array literals: `[1, 2, 3]` (homogeneous element type required).
- Nested array literals.
- Array indexing reads: `values[index]`.
- Indexed assignment: `values[index] = value`.
- `len(array)` and `len(string)` through the `length` IR opcode.
- Array `for-in` loops, lowered to length checks, indexed reads, and CFG loop
  blocks. `break` and `continue` use the normal loop target mechanism.
- Array element type information is retained as `array<T>` and validated by
  the IR verifier.

## Current boundaries

- IR `for-in` currently accepts arrays with a known element type; string `for-in`
  remains interpreter-only.
- Generic `array` function parameters have an unknown element type. Typed generic
  parameter syntax and type inference across function boundaries are future work.
- Runtime helpers such as `push`, `pop`, `insert`, `remove`, `array_sort`,
  `array_slice`, `array_concat`, `join`, and related operations are not all lowered
  to IR yet.
- Struct and enum parsing, semantic checks, construction, and runtime field/variant
  access are available in the interpreter; struct/enum AST-to-IR lowering is not
  implemented in this update.
- IR remains verified textual IR. There is no IR interpreter or native machine-code
  backend in REV14.1.

## New IR opcode

`length` returns `i64` and accepts one array or string operand. The verifier checks
its operand and result types. Array creation, get, and set operations now receive
additional structural/type validation.

## Tests

The new `orbit_language_features_tests` target runs without SDL3 by linking the
interpreter against test-only graphics stubs. The ordinary IR lowering tests also
cover array literal creation, nested arrays, indexing, indexed assignment, length,
and array `for-in` CFG generation.

## Examples

- `examples/arrays_for_in_rev14_1.orb` — interpreter demonstration with printing,
  indexing, mutation, nested arrays, and `for-in`.
- `examples/arrays_for_in_ir_rev14_1.orb` — no-print example intended for
  `orbitc ir` and `orbitc optimize` checks.
