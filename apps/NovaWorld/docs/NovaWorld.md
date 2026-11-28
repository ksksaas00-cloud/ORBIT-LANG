# NovaWorld — project notes

**Project:** NovaWorld  
**Language:** ORBIT LANG  
**Project type:** 3D voxel-world / terrain-rendering demonstration  
**Initial implementation:** DeepSeek  
**Source received:** `NovaWorld.zip`

## Purpose

NovaWorld is a small voxel-world project intended to exercise ORBIT LANG's 3D window, input, camera, asset-loading, instance-spawning, and drawing interfaces. It serves as a concrete application example in the ORBIT-LANG repository.

## Main components

### Application entry point

The top-level `main.orb`:

1. Creates a 1280×720 window titled `NOVA VOXEL IR`.
2. Loads grass, dirt, stone, and water meshes from `.orbasset` files.
3. Builds a 3×3 grid of chunks, each covering 4×4 horizontal block positions.
4. Calculates terrain height using a sine/cosine height function.
5. Spawns block instances and stores their handles in `Block` records grouped by `Chunk`.
6. Prints asset and instance counts.
7. Runs a camera/input/render loop and closes the window afterward.

The top-level loop has a 60-frame limit explicitly marked in the source as an IR infinite-loop safeguard.

### World generator

`world_gen.orb` defines:

- `Block`: world position and asset-instance handle.
- `Chunk`: chunk center coordinates and an array of blocks.
- `generate_world(...)`: divides the requested area into 4×4 chunks, calculates terrain heights, spawns instances, and returns the chunk array.

The separate `src/world_gen.orb` variant starts with empty arrays, while the top-level `world_gen.orb` uses dummy entries for type inference/array typing. Both source variants are retained unchanged.

### Math helpers

`math_utils.orb` provides:

- `calculate_radians(degrees)` — degree-to-radian conversion.
- `distance_squared(...)` — squared 3D distance between two points.

These helpers are present in the project; the supplied main path does not currently call them.

### Mesh assets

Each `.orbasset` file defines a cube-like mesh with eight vertices and twelve triangles:

| Asset | RGB color |
|---|---:|
| grass | 80, 200, 80 |
| dirt | 139, 69, 19 |
| stone | 105, 105, 105 |
| water | 50, 100, 255 |

The supplied terrain-selection logic uses water at the lowest layer, dirt below the surface, and grass at the surface. `stone.orbasset` is loaded but is not currently selected by the shown generation logic.

## Camera controls

| Input | Behavior |
|---|---|
| W / A / S / D | Horizontal camera movement |
| Left / Right | Yaw |
| Up / Down | Pitch |
| Space | Move upward |
| Q | Move downward |

Pitch is clamped to the range −85° to +85° in both main-loop variants.

## Two source layouts in the supplied archive

The archive contains two parallel layouts:

- `main.orb`, `world_gen.orb`, `math_utils.orb`, `assets/`
- `src/main.orb`, `src/world_gen.orb`, `src/math_utils.orb`

They are not byte-for-byte duplicates. The top-level `main.orb` contains inline world generation and a 60-frame limit. `src/main.orb` calls `generate_world(12, ...)` and has no explicit frame-count limit. The top-level and `src/` generator files also differ in their initial array setup.

Both layouts are preserved exactly as received. This note documents those differences rather than deciding which version should replace the other.

## Repository integration

The project is placed at `apps/NovaWorld/`. The top-level source refers to asset paths under `apps/NovaWorld/assets/`, so the documented invocation is from the repository root:

```bash
./build/orbitc run-ir apps/NovaWorld/main.orb
```

This is a source-level run instruction, not a claim that the attached archive has been freshly built or executed in the current environment. Graphics runtime support and platform-specific behavior should be checked with the target ORBIT LANG build.

## Acknowledgement

NovaWorld is included not merely as a folder of source files, but as an example of what can be built with ORBIT LANG. The documentation records the structure and behavior of the supplied implementation while preserving DeepSeek's original project files.
