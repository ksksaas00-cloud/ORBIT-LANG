# ORBIT LANG 0.7.12 — REV13 AST-to-IR Foundation

REV13 adds the first verified AST-to-IR compilation path without changing the
existing interpreter execution path.

## CLI

```text
orbitc ir <file.orb>
```

The command performs module loading, syntax parsing, semantic analysis, AST
construction, lowering, IR verification, and textual IR dumping. It does not
execute IR and does not generate native code. `orbitc run` continues to use the
existing interpreter.

## Supported lowering subset

- top-level functions with explicitly typed scalar parameters and return types;
- `void`, `bool`, `int`, `float`, and `string` (`int` maps to `i64`, `float` to `f64`);
- module-wide function signature collection, including forward and nested calls;
- typed call arguments and results, plus standalone calls to `void` functions;
- local `let`, `var`, and `const` declarations with initializers;
- mutable `var` storage represented by explicit `alloca`, `load`, and `store` IR instructions;
- assignment and numeric compound assignment (`+=`, `-=`, `*=`, `/=`); string `+=` is also supported;
- integer, floating-point, boolean, and string literals, including common escaped characters;
- references to parameters and previously declared locals;
- parenthesized expressions, unary numeric negation, and logical `!`;
- `+`, `-`, `*`, `/`, `%`, `==`, `!=`, `<`, `<=`, `>`, and `>=`;
- string concatenation through `+`;
- `if`/`else`, `while`, infinite `loop`, C-style `for`, `break`, and `continue` control flow with explicit basic blocks;
- integer and string `match` statements with literal patterns and a final `_` default arm;
- short-circuit `&&` and `||` lowered to conditional control flow and explicit boolean storage, preserving skipped right-hand-side evaluation;
- typed `return` statements and implicit return for a void function.

Arithmetic requires matching operand types; mixed numeric promotion is not
introduced by lowering. `%` is restricted to `int`. Compound assignments
require numeric values, except string `+=`. Calls resolve against the complete
module signature table, so declaration order does not matter. Calls to external
built-ins/imported functions are not yet lowered unless represented as a normal
function in the lowered module.

## Deliberate restrictions

The current public AST still carries token ranges for statement/expression
source spans rather than a fully typed expression tree. REV13 lowering uses
those validated ranges as a transitional boundary. It does not infer arbitrary
names or silently translate unsupported syntax.

Not yet lowered: `for-in` iteration, arrays, structures, enums, indexing/field
access, and general aggregate construction. Match patterns are limited to integer
and string literals plus `_`; range, enum, and destructuring patterns are not
implemented. Function calls are limited to functions declared in the current
lowered module. Branch values are not merged with PHI nodes; mutable variables
and short-circuit expression results use explicit storage.

This is a compiler foundation, not a claim of complete language coverage. There
is still no IR execution engine or native backend.

## Safety and correctness gates

- The CLI runs the existing parser and semantic analyzer before lowering.
- Function signatures are collected before bodies are lowered.
- Lowering produces a candidate module privately; the caller receives it only
  after `ir::verify` succeeds.
- Failed lowering leaves the output module empty.
- The verifier checks CFG structure, definitions/dominance, instruction shapes,
  pointer storage types, call targets, call argument types/counts, call results,
  branch conditions, and return compatibility.
- Every emitted instruction carries the source location of its source token.
- The interpreter remains the default and only execution engine in REV13.
- Unsupported constructs are errors, not silently omitted code.

## Tests

`orbit_ir_lowering_tests` covers scalar types, parameters/locals, precedence,
arithmetic, string literals/concatenation, logical not, mutable storage and
assignments, mutation across branches, forward/nested/void calls, comparisons,
`if`/`else`, `while`, `loop`, C-style `for`, nested loop control, integer/string
`match`, short-circuit logical expressions, returns, missing-return rejection,
and unsupported syntax. It runs without SDL3.
