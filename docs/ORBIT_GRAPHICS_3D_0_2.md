# ORBIT GRAPHICS 3D 0.2 — Filled Geometry & Depth

OG-3D 0.2 adds a software rasterization layer to the existing SDL3 window renderer. It keeps the existing `og_window` handle and the OG-3D namespace.

## New API

### `og3d.triangle(window, x1, y1, z1, x2, y2, z2, x3, y3, z3, red, green, blue)`

Projects and fills a triangle. RGB channels are clamped to 0..255. Triangles are clipped against the near plane. The rasterizer interpolates reciprocal depth and tests every covered pixel against the per-window Z-buffer.

### `og3d.solid_cube(window, x, y, z, size, red, green, blue)`

Draws a filled cube from 12 triangles. The Z-buffer resolves visibility between its faces and other filled geometry. `og3d.cube` remains the original wireframe primitive.

## Render controls

- `og3d.set_render_distance(window, distance)` — sets the far clipping distance; valid range 0.1..1,000,000 world units.
- `og3d.set_wireframe(window, enabled)` — when enabled, `og3d.solid_cube` uses the wireframe cube representation.
- `og3d.set_vsync(window, enabled)` — enables or disables renderer VSync through SDL3.
- `og3d.set_fps_limit(window, fps)` — caps presentation rate when VSync is off; `0` disables the cap; accepted range 0..1000.

## Rendering behavior

- The 3D color and depth buffers are isolated per window.
- The color buffer is composited over the 2D renderer during `og_window.present`.
- `og_window.clear` clears the 3D color and depth buffers as well as the 2D target.
- A depth buffer is allocated lazily on the first 3D primitive and recreated if the render output size changes.
- The 3D buffer has a 16-megapixel allocation safety limit to prevent accidental excessive memory use.
- 3D line segments now use the same depth buffer and are clipped to the near plane and viewport.

## Current limitations

- Flat RGB shading only; no texture sampling, lighting, normals, material system, mesh asset files, or model instances yet.
- Triangle back-face culling is not yet exposed.
- The 3D compositing layer is drawn over 2D commands issued before `present`; plan draw order accordingly.
- The software rasterizer prioritizes correctness and portability; performance profiling and optimized scan conversion are still planned.
- `og3d.set_wireframe` currently affects `og3d.solid_cube`; it does not globally change every primitive.

## Example

```orb
fn main() -> int {
    let window: int = og_window.create("OG-3D 0.2 depth demo", 900, 650);
    var angle: int = 0;
    og3d.set_render_distance(window, 250);
    og3d.set_vsync(window, true);

    while (og_window.poll(window)) {
        og_window.clear(window, 8, 12, 24);
        og3d.camera(window, 0, 0, 0, angle, 0, 90);
        og3d.solid_cube(window, 0, 0, 8, 3, 50, 170, 255);
        og3d.solid_cube(window, 2, 0, 12, 3, 255, 120, 50);
        og_window.present(window);
        angle += 1;
    }
    og_window.close(window);
    return 0;
}
```
