# ORBIT LANG 0.7.7-dev

## ORBIT INPUT 0.1
- Added SDL3-backed keyboard queries: `og_input.key_down` and `og_input.key_pressed`.
- Added mouse position and button queries: `mouse_x`, `mouse_y`, `mouse_down`, `mouse_pressed`.
- Added `examples/input_demo_077.orb` demonstrating keyboard movement and mouse teleport interaction.

## Language/runtime refinements
- `type_of(enumValue)` now returns the declared enum type name (e.g. `Status`) instead of the generic string `enum`.
- Added `has_index(array, index)` as an explicit alias for the existing `has` index-existence check; `has` remains backward-compatible.
- Struct debug/string output now sorts field names alphabetically for deterministic output.
- Documented `clear` returning the previous length and `remove` returning the removed value.
- Added tests for nested array indexing and assignment, enum type reflection, `has_index`, deterministic struct formatting, and ORBIT INPUT semantic signatures.
