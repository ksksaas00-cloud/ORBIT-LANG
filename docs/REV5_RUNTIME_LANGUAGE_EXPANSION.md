# ORBIT LANG 0.7.12-dev — REV5 Runtime & Language Expansion

REV5 expands the string and collection APIs while preserving the existing source syntax and REV4 runtime APIs.

## UTF-8 string behaviour

String indexing helpers use Unicode code-point positions (zero-based), not byte offsets:

- `len(text)` — number of UTF-8 code points. For arrays, it remains the element count.
- `reverse(text)` — reverses UTF-8 code points without reversing bytes inside a multi-byte character.
- `substring(text, start, length)` — extracts `length` code points from `start`.
- `char_at(text, index)` — returns one code point as a string.
- `index_of(text, needle)` — returns the code-point position of the first match, or `-1`.
- `pad_left(text, width, fill)` / `pad_right(...)` — width is measured in code points.

Malformed UTF-8 bytes are treated as individual one-byte units. `upper` and `lower` remain ASCII-only in this revision; full Unicode case folding is not claimed.

## Mathematical library additions

Trigonometric functions use radians: `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, and `atan2(y, x)`. Additional functions are `log` (natural logarithm), `log10`, `exp`, and `hypot(x, y)`. `radians(degrees)` and `degrees(radians)` convert angle units. Domain errors and non-finite results from these new functions are reported as runtime errors. `is_nan(value)` and `is_infinite(value)` complement `is_finite(value)`.

## String and collection helpers

- `split(text, separator)` — returns an array of pieces. Empty pieces, including a trailing empty piece, are preserved. The separator must not be empty.
- `join(values, separator)` — joins array values using their normal ORBIT string representation.
- `array_slice(values, start, end)` — returns a shallow copy of the half-open range `[start, end)`; requires `0 <= start <= end <= len(values)`.
- `array_concat(left, right)` — returns a new array containing both inputs; existing arrays are not modified. Result is limited to 1,000,000 elements.
- `reverse(array)` — returns a new array in reverse order; original array is unchanged.

## Additional safety limits

- `split` is limited to 1,000,000 output fields.
- `array_concat` is limited to 1,000,000 output elements.
- `join` is limited to a 16 MiB output string.
- `pad_left` and `pad_right` require an integer width from 0 to 100,000.

`join` rejects results larger than 16 MiB. String and array operations report invalid arguments/ranges as runtime errors instead of silently clamping indices.

## Fuzz testing

An optional Clang/libFuzzer target exercises the lexer, parser, and (when parsing succeeds) semantic analyzer with arbitrary byte sequences:

```bash
cmake -S . -B build-fuzz -DORBIT_BUILD_FUZZERS=ON -DCMAKE_CXX_COMPILER=clang++
cmake --build build-fuzz --target orbit_lexer_parser_fuzz
./build-fuzz/orbit_lexer_parser_fuzz -max_len=4096 -runs=100000 fuzz-corpus
```

The target is excluded from ordinary builds and requires a Clang toolchain with libFuzzer support. Keep any discovered crash input as a regression fixture before changing the implementation.

## Scope and compatibility

REV5 does not change the grammar, function declaration syntax, array literal syntax, `.orbasset` format, OG/OG-3D APIs, app package layout, or REV4 profiler/resource-monitor APIs. Existing `len` results for non-ASCII strings now count Unicode code points rather than UTF-8 bytes; this is an intentional correctness improvement.
