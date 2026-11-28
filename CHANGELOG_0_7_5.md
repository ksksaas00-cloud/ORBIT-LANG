# ORBIT LANG 0.7.5-dev

## Full integration
- Unified ORBIT APP ENGINE package manager and `.oapp` workflow with the SDL3 multi-window API.
- Retained ORBIT GRAPHICS 0.2 and integrated OG-3D 0.1 (`og3d.camera`, `og3d.line`, `og3d.cube`).
- Updated CLI and terminal version information to 0.7.5-dev.

## Language core additions
- Added immutable `const` declarations.
- Added `loop { ... }` with `break`, `continue`, and a runtime iteration guard.
- Added fixed-point degree trigonometry: `sin1000`, `cos1000`.
- Added `lerp`, `map_range`, `sign`, `is_finite`, `is_even`, and `is_odd`.
- Added `assert`, `count`, `pad_left`, and `pad_right`.
- Added `file_size`, `file_delete`, `make_dir`, and `is_dir`.
- Added regression tests and examples for the new language features.
