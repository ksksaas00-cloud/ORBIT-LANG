# ORBIT LANG 0.7.11-dev — Graphics Core Stage 1

## Added
- OG-3D 0.2 filled triangle primitive with near-plane clipping.
- Per-window software color buffer and Z-buffer.
- Filled cube primitive built from 12 triangles.
- Depth-tested 3D line rasterization with viewport clipping.
- Render distance, wireframe mode for solid cubes, VSync and FPS-limit controls.
- Lazy render-buffer allocation, resize recreation and a 16-megapixel allocation safety limit.

## Compatibility
- Existing `og3d.camera`, `og3d.line` and wireframe `og3d.cube` signatures are preserved.
- Existing OG 2D and ORBIT INPUT APIs remain unchanged.

## Not included yet
- ORBIT ASSET ENGINE implementation and `.orbasset` parser/serializer.
- Procedural texture resources and `og.create_texture`.
- Lighting, texture sampling, normals, materials, mesh instances and back-face culling.
- Full performance profiling and renderer optimization pass.

This is the first development stage of 0.7.11, not the final feature-complete release.
