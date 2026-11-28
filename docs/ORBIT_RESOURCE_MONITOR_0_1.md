# ORBIT RESOURCE MONITOR 0.1 — ORBIT LANG 0.7.12-dev REV4

Resource statistics belong to the current interpreter/application instance.

## API

All count and measurement calls take zero arguments and return an integer. The warning setter takes one integer byte count and returns a boolean:

| API | Return | Meaning |
|---|---:|---|
| `orbit.resources.asset_count()` | `int` | Loaded mesh assets |
| `orbit.resources.instance_count()` | `int` | Live mesh instances |
| `orbit.resources.vertex_count()` | `int` | Total vertices in loaded assets |
| `orbit.resources.triangle_count()` | `int` | Total triangles in loaded assets |
| `orbit.resources.window_count()` | `int` | Live windows owned by the current graphics runtime |
| `orbit.resources.estimated_bytes()` | `int` | Estimated interpreter-owned dynamic memory + asset allocations + CPU-side 3D frame buffers |
| `orbit.resources.warning_limit()` | `int` | Current soft warning threshold in bytes; default 64 MiB |
| `orbit.resources.set_warning_limit(bytes)` | `bool` | Set a soft threshold from 0 to 1 TiB; 0 disables it |
| `orbit.resources.warning_exceeded()` | `bool` | Whether the current estimate is above the configured threshold |

`estimated_bytes()` is intentionally labelled an estimate. It does not include allocator bookkeeping, native thread stacks, source/token/function tables, SDL internals, or GPU/driver allocations for SDL textures and renderers. It is not an operating-system process working-set measurement and must not be treated as an exact memory limit. The warning threshold is advisory only: it does not stop allocations or terminate the application. Query it at appropriate points in the application to implement your own response.

## Example

```orb
fn main() -> int {
    var mesh: int = og3d_asset.Create();
    og3d_asset.AddVertex(mesh, 0, 0, 0);
    og3d_asset.AddVertex(mesh, 1, 0, 0);
    og3d_asset.AddVertex(mesh, 0, 1, 0);
    og3d_asset.AddTriangle(mesh, 0, 1, 2);

    print("assets:", orbit.resources.asset_count());
    print("vertices:", orbit.resources.vertex_count());
    print("triangles:", orbit.resources.triangle_count());
    print("estimated bytes:", orbit.resources.estimated_bytes());

    og3d_asset.Unload(mesh);
    return 0;
}
```
