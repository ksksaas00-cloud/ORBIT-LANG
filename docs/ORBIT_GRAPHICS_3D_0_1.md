# ORBIT GRAPHICS 3D 0.1

OG-3D 0.1 is the first 3D layer for ORBIT LANG 0.7.6-dev. It draws into a window created by `og_window.create`. All 3D API calls use the `og3d.` prefix.

## API

### `og3d.camera(window, x, y, z, yaw, pitch, fov)`

Sets the camera for a window. Position is in world coordinates. Yaw and pitch are in degrees. Field of view must be from 10 through 150 degrees; pitch must be from -89 through 89 degrees. The default camera is at `(0, 0, 0)`, looking along positive Z, with a 90-degree field of view.

### `og3d.line(window, x1, y1, z1, x2, y2, z2, red, green, blue)`

Projects a 3D line into the window and draws it. RGB channels are clamped to 0..255. A segment with either endpoint behind the near plane is skipped in this first version.

### `og3d.cube(window, x, y, z, size, red, green, blue)`

Draws the 12 edges of a wireframe cube centered at `(x, y, z)`. Size must be positive and no greater than 100000.

## Example

```orb
fn main() -> int {
    let window: int = og_window.create("OG-3D 0.1 — rotating cube", 900, 650);
    var yaw: int = 0;

    while (og_window.poll(window)) {
        og_window.clear(window, 8, 12, 24);
        og3d.camera(window, 0, 0, 0, yaw, 0, 90);
        og3d.cube(window, 0, 0, 7, 3, 40, 170, 255);
        og_window.present(window);
        og_window.delay(16);

        yaw += 2;
        if (yaw >= 360) { yaw = 0; }
    }

    og_window.close(window);
    return 0;
}
```

## Current limitations

- Wireframe only; no filled triangles or surfaces.
- No depth buffer, occlusion sorting, lighting, textures, or mesh loading.
- No clipping for lines crossing the near plane; those segments are skipped.
- Camera and geometry are rendered immediately into the existing 2D window renderer.

These are intentional limits of the first milestone, not claims of a complete 3D engine.
