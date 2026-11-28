# ORBIT IR Runtime — REV9.1 parity stage

REV9.1 extends the independent ORBIT IR Runtime with a first useful slice of the source Interpreter's standard built-ins. These operations are lowered as typed `intrinsic.call` instructions and executed by the IR engine; they do not call back into the source Interpreter.

## Implemented in REV9.1

| Group | Built-ins |
|---|---|
| Strings | `len`, `trim`, `trim_start`, `trim_end`, `reverse`, `contains`, `starts_with`, `ends_with`, `replace`, `repeat`, `index_of`, `last_index_of`, `split`, `join` |
| Arrays | `clear`, `has`, `has_index`, `insert`, `remove`, `array_capacity`, `array_reserve`, `array_shrink_to_fit` |
| Files | `read_text`, `write_text`, `append_text`, `file_exists`, `file_size`, `file_delete`, `make_dir`, `is_dir`, `is_file`, `list_dir`, `read_lines`, `write_lines` |
| Paths | `path_join`, `path_absolute`, `path_normalize`, `path_filename`, `path_stem`, `path_extension`, `path_parent`, `path_is_absolute`, `copy_file`, `rename_path` |
| Time and random | `clock_ms`, `sleep_ms`, `current_dir`, `random_int`, `random_float` |

## Important semantics

- `reverse(array)` creates a reversed array; it does not mutate the input array.
- `has(array, index)` and `has_index(array, index)` test whether the index is valid. They do not search for a value.
- `clear(array)` returns the number of elements that were present before clearing.
- `remove(array, index)` returns the removed element.
- Directory listings are sorted for deterministic output.
- File and path operations use UTF-8 path conversion at the IR boundary.

## Regression

Run from the project root:

```sh
orbitc ir examples/rev9_runtime_parity.orb
orbitc run-ir examples/rev9_runtime_parity.orb
```

The example also runs through the ordinary source Interpreter. Its stdout is expected to match the IR Runtime output.

## Not yet implemented in IR

Unicode case conversion and full Unicode whitespace trimming; string classification helpers; JSON and HTTP helpers; numeric classification and conversion helpers; `array_slice`, `array_concat`, `array_sort`, `array_find`, `array_map`, and `array_filter`; profiler/resource introspection; legacy global `og_init` / `og_*`; full UI execution and application orchestration. These remain explicit parity tasks, not implied support.
