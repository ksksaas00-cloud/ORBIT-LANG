# ORBIT LANG 0.7.6-dev

## Language core
- Added `struct` and `enum` declaration keywords.
- Added square-bracket tokens and array literal parsing.
- Added runtime arrays with indexing, mutation, nested values and collection helpers.
- Added user-defined structures with named field initialization, field access and field assignment.
- Added enum variants with typed values and equality.
- Extended `len`, `type_of`, `is_empty`, `print` and `str` for new data values.
- Added parser and runtime checks for invalid structure fields, enum variants and array bounds.

## Compatibility
- Existing 0.7.5 syntax and APP ENGINE / OG / OG-3D APIs are retained.
