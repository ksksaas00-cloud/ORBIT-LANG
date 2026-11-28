# NovaWorld

**NovaWorld** — voxel-world demonstration project written in ORBIT LANG. Its initial implementation was created by DeepSeek and is included in the ORBIT-LANG repository as a project example and a record of that collaboration.

## What is included

- `main.orb` — top-level runnable implementation. It creates a window, loads four `.orbasset` block meshes, generates a small chunk grid, spawns block instances, and renders them through the ORBIT 3D asset API.
- `world_gen.orb` — extracted world-generation routine, organized around `Chunk` and `Block` structures.
- `math_utils.orb` — small mathematical helper module.
- `assets/` — mesh assets for grass, dirt, stone, and water.
- `src/` — an alternate/refactored source layout with `main.orb`, `world_gen.orb`, and `math_utils.orb`.

## Controls

| Key | Action |
|---|---|
| W / A / S / D | Move the camera in the horizontal plane |
| Left / Right | Change camera yaw |
| Up / Down | Change camera pitch |
| Space / Q | Move camera vertically |

The top-level `main.orb` currently limits its render loop to 60 frames as an IR execution safeguard. The `src/main.orb` variant does not contain that frame-count limit.

## World generation

The generator divides the requested world area into 4×4 chunks. For each horizontal block position, terrain height is calculated from sine and cosine functions. Blocks are spawned as asset instances and stored in chunk block arrays.

The top-level `main.orb` currently builds a 3×3 chunk grid directly. The `src/main.orb` version calls `generate_world(12, ...)`, using the separate generator module.

## Assets

- `grass.orbasset` — green block mesh
- `dirt.orbasset` — brown block mesh
- `stone.orbasset` — gray block mesh
- `water.orbasset` — blue block mesh

All four assets are loaded by the current implementations. In the supplied generator code, terrain layers are selected from grass, dirt, and water; the stone asset is loaded but is not currently selected for spawning.

## Running

Run from the ORBIT-LANG repository root so the asset paths in the top-level implementation resolve:

```bash
./build/orbitc run-ir apps/NovaWorld/main.orb
```

The exact command and graphics availability depend on the local ORBIT LANG build and its SDL3-backed graphics support. The source archive itself does not establish that the project has been verified on every platform.

## Source layout note

The supplied archive contains both a top-level implementation and a `src/` variant, plus matching helper/generator files in both locations. They are preserved as supplied; this documentation does not silently merge or rewrite the two variants.
