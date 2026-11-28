# ORBIT LANG REV8 — Stage 5: array map and filter

Stage 5 adds two callback-based collection operations without changing existing array syntax.

- `array_map(array, "function_name")` transforms each element into the callback's return value.
- `array_filter(array, "predicate_name")` keeps original elements whose callback result is truthy.

The callback must name an existing user-defined function with exactly one parameter and a non-void return type. The source array is unchanged. Both functions return a new array and reject inputs larger than 1,000,000 elements. Function callbacks are represented by strings for now; first-class function values and lambda expressions remain future language work.

Static result element type is `any` for now because callback return-type inference is not implemented. Existing typed array inference and all previous built-ins remain unchanged.

Regression tests cover mapping, filtering, source preservation by implementation, missing callbacks, and invalid callback arity.
