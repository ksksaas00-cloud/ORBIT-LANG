# ORBIT ASSET ENGINE 0.1

Status: implemented in ORBIT LANG 0.7.12-dev. This release stores reusable CPU-side triangle meshes and instances. OG-3D renders an instance through the destination `og_window`, so asset data is not tied to an SDL renderer.

## API

- `og3d_asset.Create()` — create an empty mesh asset; returns an asset handle.
- `og3d_asset.Clone(asset)` — deep-copy an asset into an independent mesh handle.
- `og3d_asset.Clear(asset)` — remove all vertices and triangles while preserving name and RGB colour.
- `og3d_asset.SetVertex(asset, index, x, y, z)` — update an existing zero-based vertex.
- `og3d_asset.VertexCount(asset)` / `TriangleCount(asset)` — inspect mesh geometry counts.
- `og3d_asset.AddVertex(asset, x, y, z)` — append a finite vertex; indices are zero-based.
- `og3d_asset.AddTriangle(asset, a, b, c)` — append a triangle using existing vertex indices.
- `og3d_asset.SetColor(asset, r, g, b)` — set flat RGB colour (0–255).
- `og3d_asset.SetName(asset, name)` — set a non-empty asset name (maximum 128 bytes).
- `og3d_asset.Save(asset, path)` — save `.orbasset` version 1; returns bool.
- `og3d_asset.Load(path)` — validate and load an asset; returns a new handle.
- `og3d_asset.Validate(path)` — validate a file without retaining it; returns bool.
- `og3d_asset.Spawn(asset, x, y, z)` — create an instance; returns an instance handle.
- `og3d_asset.SetPosition(instance, x, y, z)` — set world position.
- `og3d_asset.SetRotation(instance, x, y, z)` — set Euler rotation in degrees.
- `og3d_asset.SetScale(instance, x, y, z)` — set non-zero scale on each axis.
- `og3d_asset.SetVisible(instance, bool)` — toggle drawing.
- `og3d_asset.Draw(window, instance)` — transform and submit its triangles to OG-3D's depth-tested triangle renderer.
- `og3d_asset.Remove(instance)` — remove an instance.
- `og3d_asset.Unload(asset)` — release an asset. It is rejected while instances still reference it.
- `og3d_asset.AssetCount()` / `InstanceCount()` — current resource counts.

The asset handle and instance handle are integer IDs. `Save`, `Load`, and `Validate` accept ordinary file paths relative to the program's working directory. When launched with `app run <id>`, that directory is the application package root, so use paths such as `assets/wall.orbasset`.

## `.orbasset` version 1 text format

```text
ORBIT_ASSET 1
NAME "asset"
COLOR 60 180 255
VERTICES 3
-1 -1 0
1 -1 0
0 1 0
TRIANGLES 1
0 1 2
```

The loader checks the header/version, counts, finite vertex coordinates, RGB range, triangle indices, truncation, and trailing data. Limits: 100,000 vertices and 200,000 triangles per asset.

## Example

See `examples/asset_engine_012.orb`.

## Current scope and limitations

- Meshes are triangle lists with one flat RGB colour per asset.
- Instances support position, Euler rotation, scale, and visibility.
- Rendering uses OG-3D's existing software rasterizer and Z-buffer.
- Textures, materials, normals, lighting, parent-child transforms, LOD, cache budgets, and procedural OG texture resources are not implemented in 0.1. The earlier design document explains the planned renderer-independent texture bridge; these features are deliberately deferred rather than represented by non-functional API calls.
- `SetScale` rejects zero or non-finite components. Negative scale is currently accepted.

