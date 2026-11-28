# ORBIT LANG 0.7.14-dev REV9.2 — IR Runtime Parity Expansion

REV9.2 continues the independent ORBIT IR Runtime work. The implementation is additive and preserves the source `run` path and the REV9.1 intrinsic set.

## Added to source-to-IR lowering, verification and independent IR execution

- Unicode-aware `upper`, `lower`, `trim`, `trim_start`, and `trim_end` using the language runtime's supported simple case mappings and whitespace ranges, including Cyrillic and Ё/ё.
- UTF-8 code-point `substring(text, start, length)` and `char_at(text, index)`.
- Value/type helpers: `type_of`, `is_number`, `is_string`, `is_bool`, `is_empty`, `is_finite`, `is_nan`, `is_infinite`, `is_even`, `is_odd`, `sign`.
- Text classifiers: `is_ascii`, `is_alpha`, `is_digit`, `is_alnum`, `is_whitespace`.
- JSON helpers: `json_escape` and `json_get_string`.
- Conversions and utility helpers: string-aware `to_int` / `to_float`, `str`, `map_range`, and `assert`.
- Array helpers: `array_slice`, `array_concat`, `array_sort`, `array_find`, `array_map`, and `array_filter`.
- `array_map` and `array_filter` resolve a named callback in the IR module and execute it through the IR call engine. `array_filter` uses source-runtime truthiness semantics.
- Verifier arity/result contracts and source-lowering type checks for the added intrinsic family.
- End-to-end parity example `examples/rev9_2_runtime_parity.orb` and CTest registration.

## Verification

- `orbitc` builds with `ORBIT_BUILD_FULL_RUNTIME=OFF` (SDL-free compiler core).
- `orbitc ir examples/rev9_2_runtime_parity.orb` succeeds.
- `orbitc run` and `orbitc run-ir` produce byte-for-byte identical stdout for the REV9.2 regression.
- Full CTest suite: 17/17 passed in the headless configuration.

## Compatibility and limits

- Existing `orbitc run` and all earlier IR execution paths remain available.
- Unicode handling intentionally matches the language runtime's current simple code-point tables; it is not a complete Unicode case-folding implementation.
- `json_get_string` retains the existing lightweight string-key extractor behavior; it is not a full JSON parser and does not expose nested/object/array values or numeric/boolean decoding.
- Named callbacks are currently required for `array_map` / `array_filter`; closures and anonymous function values are not introduced.
- This revision does not implement native machine-code emission, object/PE writing, linking, a self-hosted compiler, or a native EXE pipeline. Machine IR remains the existing restricted preparation stage.
- Live SDL3 graphics were not exercised by the headless build (`ORBIT_BUILD_FULL_RUNTIME=OFF`).
