# ORBIT LANG 0.7.12-dev — REV14.1

## Added
- Interpreter regression tests for arrays, array/string `for-in`, nested structs,
  enum variants, field access, and field mutation.
- IR `length` opcode for arrays and strings.
- IR lowering for homogeneous and nested array literals.
- IR lowering for array indexing and indexed assignment.
- IR lowering for `len(array)` and `len(string)`.
- IR lowering for array-based `for-in` loops with `break`/`continue` CFG targets.
- Verifier checks for array creation, array indexing, array mutation, and length.

## Fixed
- Semantic expression inference now skips builtin call arguments after recording
  the builtin return type. This prevents an array argument such as `values` from
  incorrectly overriding the inferred integer result of `total + len(values)`.
- Added a standalone SDL-independent interpreter regression target.

## Not yet implemented
- String `for-in` lowering, typed array parameters, all array utility calls in IR,
  struct/enum AST-to-IR lowering, IR execution, and native machine-code generation.
