# ORBIT LANG 0.7.12-dev — REV8 Stage 4: array utilities

## Added

- Added `array_find(array, value)`, returning the first matching zero-based index or `-1`.
- Added `array_sort(array)`, returning a sorted copy without modifying the source.
- Numeric arrays sort in ascending numeric order; string arrays sort in ascending UTF-8 byte order.
- Mixed/unsupported arrays are rejected with a runtime diagnostic rather than silently ordered.
- `array_sort` preserves Stage 3 static element-type inference; `array_find` returns `int`.
- Added regression tests and `examples/array_utilities_rev8.orb`.

## Compatibility

Existing array APIs, runtime array representation, and Stage 1–3 syntax remain unchanged.
