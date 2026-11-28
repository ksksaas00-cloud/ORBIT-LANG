# ORBIT IR Runtime — REV9.2

REV9.2 broadens the independent IR runtime's built-in coverage. Calls are lowered to typed `intrinsic.call` instructions, checked by the IR verifier and dispatched by the IR engine. The IR runtime does not invoke the source Interpreter for these operations.

## String and Unicode operations

- `upper`, `lower`, `trim`, `trim_start`, `trim_end`
- `substring(text, start, length)`, `char_at(text, index)`

String indexes and lengths are UTF-8 code-point based. Case mapping and whitespace handling mirror the language runtime's current supported simple Unicode ranges, including Cyrillic and Ё/ё; they do not claim complete Unicode normalization or case folding.

## Value inspection and conversion

- `type_of`, `is_number`, `is_string`, `is_bool`, `is_empty`
- `is_finite`, `is_nan`, `is_infinite`, `is_even`, `is_odd`, `sign`
- `is_ascii`, `is_alpha`, `is_digit`, `is_alnum`, `is_whitespace`
- `to_int`, `to_float`, `str`, `map_range`, `assert`

The source Interpreter's numeric-string conversion behavior is retained. `array_map` and `array_filter` accept a function name string; the named function must accept exactly one argument and return a value. The IR engine executes that callback with its normal call-depth and instruction-budget controls.

## Arrays

- `array_slice(array, start, end)` returns a copy of the half-open range.
- `array_concat(left, right)` returns a new array, capped at 1,000,000 elements.
- `array_sort(array)` returns a stable sorted copy of homogeneous numeric or string values.
- `array_find(array, value)` returns the first index or `-1`.
- `array_map(array, "function_name")` maps a named one-argument IR function.
- `array_filter(array, "function_name")` retains items whose callback result is truthy.

## JSON helpers

- `json_escape(string)` escapes quotes, backslashes, control characters and common JSON escapes.
- `json_get_string(json_text, key)` extracts a simple string-valued key using the same lightweight behavior as the source runtime. It is not a full JSON parser.

## Regression

`examples/rev9_2_runtime_parity.orb` covers the operations above. Run:

```bash
orbitc ir examples/rev9_2_runtime_parity.orb
orbitc run examples/rev9_2_runtime_parity.orb
orbitc run-ir examples/rev9_2_runtime_parity.orb
```

The regression output from `run` and `run-ir` must match exactly. CTest registers it as `orbit_ir_runtime_parity_rev9_2`.

## Not included in REV9.2

The native machine-code backend, object/PE writer, linker, native EXE output and self-hosting remain unimplemented. Full graphics rendering is not verified by the headless compiler-core build.
