# ORBIT LANG 0.7.14-dev REV5

## IR type propagation and diagnostics

- Refine legacy `array` struct fields from a concrete array initializer (`array<i64>`, `array<f64>`, etc.) before lowering subsequent field reads. `field.get` now carries the inferred element type, allowing `for-in` and indexed reads over arrays stored in structures.
- Reject an empty `[]` literal during IR lowering with an actionable diagnostic explaining that the element type is unknown. REV5 does not yet add `array<T>` source syntax.
- Add call-form `get(array, index)` lowering to the same typed `array.get` opcode used by `array[index]`.
- Add scalar `to_string` and `write_text(path, contents)` IR intrinsic representations with verifier checks. These are lowering contracts only; no IR interpreter or native runtime bridge is implied.
- Diagnostics now print `file:line:column`, the source line, and a caret when source text is available.

## Documentation

- Add a capability matrix distinguishing Interpreter, ORBIT IR, and Machine IR. Explicitly list the unsupported REV5 requests so users do not confuse language/runtime support with backend support.
- Add this changelog with separate compatibility sections.

## Breaking changes

- `orbitc ir` now rejects an empty array literal `[]` immediately with a specific type-inference diagnostic instead of allowing it to fail later in `for-in` lowering. Existing non-empty array literals are unchanged.

## Behavior changes

- `get(arr, i)` is now accepted by IR lowering and emits `array.get`; `arr[i]` remains unchanged.
- Struct fields declared with the legacy unparameterized `array` type are refined from a concrete initializer where possible. Inconsistent later initializers are rejected by the existing type compatibility checks.
- `to_string` and `write_text` now lower to typed IR intrinsics. They are not yet executable through an IR interpreter or Machine IR.

## Not implemented in REV5

- Generic source syntax `array<T>` and typed empty-array construction.
- `run-ir`, SSA execution, or differential interpreter-vs-IR testing.
- `for-in` index/value pairs, string interpolation, and multi-argument print.
- Full Machine IR support for ordinary calls, math/conversion intrinsics, arrays, structs, or FFI.
- Native instruction selection, object-file emission, linker integration, and `.exe` generation.

## Tests

- Added IR lowering regression coverage for struct array type propagation, `get`, `to_string`, `write_text`, and the empty-array diagnostic.
- Full test status must be confirmed on the target Windows UCRT64 toolchain before treating REV5 as release-verified.
