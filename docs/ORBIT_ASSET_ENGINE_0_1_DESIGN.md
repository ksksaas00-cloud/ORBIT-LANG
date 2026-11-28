# ORBIT ASSET ENGINE 0.1 — Design Proposal

Status: design only. These calls are not implemented in this development stage.

The Asset Engine will own reusable CPU-side asset data and instance metadata. OG-3D remains responsible for rendering; OG remains responsible for 2D drawing operations. Keeping asset data independent of a particular SDL renderer allows one asset to be instantiated in more than one `og_window` without sharing renderer-bound SDL texture handles.

## Planned API

### Asset lifecycle

```orb
let wall = og3d_asset.Create();
let loaded_wall = og3d_asset.Load("assets/wall.orbasset");
og3d_asset.Save(wall, "assets/generated_wall.orbasset");
og3d_asset.Validate("assets/wall.orbasset");
og3d_asset.Unload(loaded_wall);
```

### Instances

```orb
let wall_a = og3d_asset.Spawn(wall, 0, 0, 5);
let wall_b = og3d_asset.Spawn(wall, 4, 0, 5);
og3d_asset.SetPosition(wall_b, 4, 0, 6);
og3d_asset.SetRotation(wall_b, 0, 90, 0);
og3d_asset.SetScale(wall_b, 2, 2, 2);
og3d_asset.SetVisible(wall_b, true);
og3d_asset.Remove(wall_a);
```

### Geometry and material data

Planned commands include `og3d_asset.AddVertex`, `AddTriangle`, `SetColor`, `SetTexture`, `SetMaterial`, `SetName` and `GetStats`. The first file format revision should store a version, asset type, bounds, geometry, material references and validation metadata. It must reject unsupported versions, truncated data, invalid indices, non-finite coordinates and unreasonable allocation sizes.

## Procedural texture direction

The existing OG drawing functions target the legacy OG window renderer. SDL textures are renderer-specific, so an SDL texture created by the legacy OG renderer cannot safely be passed directly to an `og_window` renderer. The intended bridge is renderer-independent texture/image data, or a clearly scoped render-target API tied to the destination window. This choice must be settled before exposing `og.create_texture` as a stable API.

The desired workflow remains:

1. Create a texture resource from ORBIT code.
2. Draw 2D primitives into that resource using an OG drawing context.
3. Attach the image resource to an Asset Engine material.
4. Let OG-3D upload/cache the image for the renderer that owns the destination window.
5. Save the asset and image data in `.orbasset`.

## Optimization and control API direction

The following are candidates, not implemented commands:

- Asset memory: `og3d_asset.GetStats`, `Unload`, `ClearCache`, `SetCacheBudget`.
- Visibility and culling: `SetVisible`, `SetRenderLayer`, `SetBounds`, `SetLod`.
- Renderer controls: `og3d.set_quality`, `set_backface_culling`, `set_shadows`, `set_texture_filter`, `set_resolution_scale`.
- Frame diagnostics: `og3d.get_draw_calls`, `get_triangle_count`, `get_frame_time`, `get_memory_usage`.
- Scene control: `og3d_asset.SetPosition`, `SetRotation`, `SetScale`, `SetParent`, `SetActive`.

Controls should only be added when their behavior can be measured and tested. Avoid no-op switches and avoid making every tuning parameter a language keyword; namespaced APIs are easier to version and validate.

## Planned implementation order

1. Stabilize OG-3D 0.2 depth and filled geometry.
2. Add geometry and material structures to Asset Engine.
3. Define and validate `.orbasset` version 1.
4. Implement load/save and instance lifecycle.
5. Add renderer-independent procedural textures and OG drawing context.
6. Add texture sampling and material rendering in OG-3D.
7. Add profiling, cache budgets, LOD and further performance controls.
