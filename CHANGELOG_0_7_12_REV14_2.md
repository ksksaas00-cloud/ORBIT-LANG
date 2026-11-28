# ORBIT LANG 0.7.12 — REV14.2

## IR language-type expansion

- Added module-level struct and enum definitions to the IR.
- Added typed `struct.create`, `field.get`, `field.set`, and `enum.create` lowering.
- Struct initializers are checked for unknown, duplicate, missing, and mistyped fields.
- Struct field reads and writes are checked against declared field types.
- Added enum variant validation during lowering and IR verification.
- Added `string.get` for UTF-8 code-point extraction.
- Extended `for-in` lowering to arrays and strings. String loops use the same Unicode code-point iteration model as the interpreter (`len` plus `string.get`).
- Extended enum values as valid typed IR values and comparisons.
- Optimizer treats `string.get`, `enum.create`, `struct.create`, and `field.get` as pure operations; field writes remain side effects.

## Boundaries

- This revision still generates IR; it does not execute IR or emit native machine code.
- Enum payloads/associated-data variants are not part of the current source syntax.
- Enum `match` lowering is not yet a completed/verified feature.
- UTF-8 correctness of `string.get` is an IR semantic contract for a future executor/backend; this revision does not include an IR executor.
