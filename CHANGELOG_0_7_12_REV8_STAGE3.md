# ORBIT LANG 0.7.12-dev — REV8 Stage 3: typed array access

## Added

- Added static element-type inference for `get`, `pop`, and `remove`.
- Array literals infer a common element type, with `int`/`float` promotion to `float`.
- Known array element types propagate through `split`, `read_lines`, `list_dir`, `array_slice`, `reverse`, and `array_concat`.
- `push`, `insert`, `set`, and direct indexed assignment refine the element type of a known array variable; conflicting or unknown values safely degrade the element type to `any`.
- `for-in` now reuses the shared array element-type inference.
- Unknown or heterogeneous arrays retain `any` as a safe fallback.
- Added Stage 3 semantic regression tests and `examples/typed_get_rev8.orb`.

## Compatibility

The runtime array representation and runtime bounds checks are unchanged. Existing source code remains compatible.
