# ORBIT LANG 0.7.12-dev

## ORBIT ASSET ENGINE 0.1 — revision 2
- Added reusable CPU-side triangle mesh assets and independent instance handles.
- Added mesh creation, vertex/triangle construction, RGB colour and naming, save/load/validate, transforms, visibility, draw, remove and unload APIs.
- Added `.orbasset` version 1 with bounded counts and strict validation of data and triangle indices.
- Added OG-3D rendering for asset instances using the existing depth-tested triangle path.
- Added SDL-independent Asset Engine regression tests and a runnable language example.
- Added deep-copy cloning with independent mesh data (`Clone`).
- Added safe geometry editing (`SetVertex`) and mesh reset (`Clear`, preserving name and base colour).
- Added mesh inspection counters (`VertexCount`, `TriangleCount`).
- Expanded regression coverage for clone isolation, invalid indices, non-finite coordinates and clear/rebuild workflows.

## Compatibility
- Carries forward the ORBIT LANG 0.7.11-dev graphics, OG-3D 0.2, OI 0.1, App Engine 0.2, lexer/parser and semantic fixes.
- No language keywords or grammar changes.

## Deferred
- Texture resources, texture sampling, materials, lighting, normals, LOD, cache budgets and profiler APIs remain future work. No placeholder/no-op controls were added.


## REV3 follow-up

See `CHANGELOG_0_7_12_REV3.md` for the package-relative application working directory and asset path diagnostic improvements.
