# ORBIT LANG 0.7.14-dev REV8 — ORBIT IR Runtime Parity Expansion

## Added

- Added ORBIT ASSET ENGINE 0.1 lowering for the complete `og3d_asset.*` method family.
- Added IR execution for asset creation, cloning, clearing, vertex/triangle editing, color/name configuration, `.orbasset` validation and persistence, loading, spawning, transforms, visibility, draw, remove/unload, and asset/instance counters.
- Asset `Draw` applies instance scale and Euler rotations, translates mesh vertices, then submits each triangle through the active typed `GraphicsDevice`.
- IR execution owns an AssetEngine when no external asset engine is supplied; CLI and terminal execution paths provide a per-run engine alongside the graphics backend.
- Added `examples/asset_ir_runtime.orb` covering the non-window asset lifecycle.
- Added CTest coverage for asset lowering and headless IR execution.

## Compatibility

- Ordinary source `run` remains unchanged.
- No source-language syntax or public Asset Engine API changes.
- Existing graphics IR instructions remain typed and unchanged.
- Machine IR does not yet lower asset or graphics instructions.

## Verification

- GCC 14.2.0, CMake, `ORBIT_BUILD_FULL_RUNTIME=OFF`.
- Full compiler-core build completed.
- All CTest targets passed after REV8 changes (see test run attached to this revision).
- `orbitc ir examples/asset_engine_012.orb` and `orbitc ir examples/asset_mesh_edit_012.orb` both lower and verify.
- `orbitc run-ir examples/asset_mesh_edit_012.orb` succeeds.
- `orbitc run-ir examples/asset_engine_012.orb` reaches the expected runtime error in a headless build because its first window instruction has no active graphics backend; the full SDL3 runtime is required to test actual rendering.

## Remaining parity gaps

REV8 is a parity expansion, not a claim of complete source-runtime equivalence. The following remain to be brought into IR: the legacy global `og_init` / `og_*` drawing API; the broader source built-in set (string/array/filesystem/network/JSON/time/random helpers beyond the existing IR intrinsics); profiler/resource introspection; and UI-specific execution. ORBIT APP ENGINE package orchestration and terminal shell commands remain host-level workflows rather than source-language IR instructions. Native machine-code/object generation is also separate unfinished work.
