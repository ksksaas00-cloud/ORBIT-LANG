# ORBIT LANG 0.7.12-dev — REV8 / Stage 1

## Added

- Added `for (item in iterable) { ... }` iteration over arrays and strings.
- Preserved the existing C-style `for (init; condition; increment)` loop.
- Array iteration follows index order and uses a shallow snapshot of the element list for predictable traversal if the source array is changed in the body.
- String iteration yields one UTF-8 code point as a `string` per iteration. Malformed UTF-8 bytes follow the runtime's existing one-byte fallback behaviour.
- The iteration variable is immutable and scoped to the loop body.
- Existing `break`, `continue`, and `return` work inside for-in loops.
- Added a one-million-iteration safety limit consistent with other loops.
- Added parser and semantic checks for iterable type and loop-variable scope.

## Tests

- Array traversal and accumulation.
- Inline array literal traversal and shadowing of an outer variable.
- UTF-8 traversal across ASCII, Cyrillic, and a four-byte Unicode code point.
- `break` and `continue` behaviour.
- Rejection of non-iterable values, assignment to the immutable loop variable, and use of the loop variable after its scope.
- Existing C-style loop regression coverage retained.

## Notes

This is the first implementation stage of REV8, not the complete REV8 release. `match`, typed `get`, error handling, lambdas, modules, and the remaining library work are not part of this stage.


## REV8 Stage 2 — match statements

- Added `match (value)` statement syntax with integer and string literal patterns.
- Added negative integer patterns and `_` as an optional final default arm.
- Added duplicate-pattern, default-order, selector-type, and pattern-type validation.
- Added per-arm lexical scopes and runtime execution of the first matching arm only.
- Added nested-match and loop-control coverage.
- Existing C-style `for` and REV8 `for-in` remain supported.


## REV8 Stage 3 — typed array access

- `get`, `pop`, and `remove` preserve statically known array element types.
- Array literals and common array-producing built-ins propagate element type metadata.
- `push`, `insert`, `set`, and direct indexed assignment refine known element types; heterogeneous/unknown arrays fall back to `any`.
- `for-in` shares the same array element-type inference.


## REV8 Stage 4 — array utilities

- Added `array_find(array, value)`, returning the first matching index or `-1`.
- Added `array_sort(array)`, returning an ascending sorted copy for homogeneous numeric or string arrays.
- Numeric sorting supports mixed `int`/`float`; string sorting uses bytewise UTF-8 order.
- `array_sort` preserves Stage 3 element-type inference; the source array is never modified.
- Unsupported mixed arrays produce a runtime diagnostic.
