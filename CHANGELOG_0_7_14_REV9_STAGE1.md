# ORBIT LANG 0.7.14-dev REV9 Stage 1 — IR Runtime Parity Foundation

REV9 Stage 1 begins closing the gap between the source Interpreter and the independent ORBIT IR Runtime. The work is additive: the existing source `run` path and previously implemented IR instructions remain intact.

## Added

- Extended IR intrinsic lowering and verification for common string, array, filesystem, path, timing and random-number operations.
- Added IR execution for `len`, `trim`, `trim_start`, `trim_end`, `reverse`, `contains`, `starts_with`, `ends_with`, `replace`, `repeat`, `index_of`, `last_index_of`, `split` and `join`.
- Added IR execution for array helpers `clear`, `has`, `has_index`, `insert`, `remove`, `array_capacity`, `array_reserve` and `array_shrink_to_fit`.
- Added IR execution for `random_int`, `random_float`, `clock_ms`, `sleep_ms` and `current_dir`.
- Added IR execution for filesystem and path helpers including `read_text`, `write_text`, `append_text`, `file_exists`, `file_size`, `file_delete`, `make_dir`, `is_dir`, `is_file`, `list_dir`, `read_lines`, `write_lines`, path composition/decomposition, copy and rename.
- Added `examples/rev9_runtime_parity.orb`, an end-to-end source-to-IR regression covering strings, arrays and text-file operations.
- Added direct IR runtime regression coverage for trimming, length and joining arrays.

## Compatibility

- Existing `orbitc run` continues to use the source Interpreter.
- Existing `orbitc run-ir` executes the newly supported operations without invoking the source Interpreter.
- No source syntax or public API changes are introduced.
- The supported IR intrinsic subset is larger, but full source-runtime parity is not yet achieved.

## Verification

- GCC 14.2.0, CMake, `ORBIT_BUILD_FULL_RUNTIME=OFF`.
- `orbitc ir examples/rev9_runtime_parity.orb` succeeds and verifies the generated IR.
- `orbitc run-ir examples/rev9_runtime_parity.orb` succeeds; output confirms string, array and file operations.
- `orbit_ir_runtime_tests` builds and passes with new string/array regression cases.
- Full CTest suite and Windows/MSYS2 UCRT64 validation remain to be completed for this stage.

## Remaining parity gaps

- Unicode-aware case conversion and whitespace handling; string classification helpers.
- JSON helpers, HTTP client integration, numeric classifiers, conversion and formatting helpers.
- Remaining array algorithms (`array_slice`, `array_concat`, `array_sort`, `array_find`, `array_map`, `array_filter`) and additional collection behavior.
- Profiler/resource introspection and legacy global `og_init` / `og_*` graphics API.
- UI execution and full application orchestration in IR.
- Native machine-code generation, object emission and executable writing remain separate future milestones.
