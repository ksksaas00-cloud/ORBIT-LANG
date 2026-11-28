# ORBIT LANG 0.7.12-dev — REV5

## Runtime & language expansion

- Fixed UTF-8 byte-reversal behaviour: `reverse(text)` now reverses code points, preserving multi-byte characters.
- `len(text)`, `index_of(text, needle)`, and `pad_left` / `pad_right` now use UTF-8 code-point positions/width. Array length/index behaviour is unchanged.
- Added `substring(text, start, length)` and `char_at(text, index)`.
- Added `split(text, separator)` and `join(array, separator)`. `split` preserves empty fields; empty separators are rejected.
- Extended `reverse` to arrays (returns a new array).
- Added non-mutating `array_slice(array, start, end)` and `array_concat(left, right)`.
- Added radian-based trigonometry (`sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`), logarithms, `exp`, `hypot`, and angle conversion helpers.
- Added numeric predicates `is_nan` and `is_infinite`.
- Added explicit output-size limits and strict integer width validation for padding.
- Added optional Clang/libFuzzer target for lexer/parser fuzz testing (`ORBIT_BUILD_FUZZERS=ON`).
- Added regression tests for Cyrillic UTF-8 handling, empty split fields, array operations, and invalid ranges.

## Compatibility

No grammar, graphics, input, app package, asset format, profiler, or resource-monitor changes. `len` for non-ASCII strings intentionally changes from UTF-8 byte count to Unicode code-point count. `upper` and `lower` remain ASCII-only.

## Verification

Development-container core tests, APP ENGINE tests, ASSET ENGINE tests, both REV5 examples, and 20,000 Clang/libFuzzer runs completed successfully. The core suite used a no-render graphics stub, so a real Windows/SDL3 build and the user's 3D app still need to be checked. See `docs/REV5_VERIFICATION.md`.
