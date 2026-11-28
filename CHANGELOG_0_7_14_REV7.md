# ORBIT LANG 0.7.14-dev REV7

## Native graphics instructions in ORBIT IR

REV7 lowers the existing typed graphics API directly into dedicated ORBIT IR instructions. The IR runtime executes these instructions through a typed graphics-device interface; it does not use `call.external`, string-based dynamic host lookup, or a generic host-call registry.

### Native instruction groups

- `graphics.window.*`: create, clear, rectangle, text, present, poll, close, set title, set size and delay.
- `graphics.input.*`: keyboard down/pressed, text input, mouse position, mouse down/pressed.
- `graphics.3d.*`: camera, line, wireframe cube, solid cube, triangle, render distance, wireframe, VSync and FPS limit.

### Source APIs lowered

- `og_window.*`
- `og_input.*`
- `og3d.*`
- Legacy window aliases `gfx_window`, `gfx_clear`, `gfx_rect`, `gfx_present`, `gfx_poll`, `gfx_close` and `gfx_delay`.

The platform backend remains responsible for SDL/window-system operations and rasterization. The IR instruction set and runtime own the operation semantics and typed arguments/results. A build without the full graphics runtime can still parse, lower, verify and dump graphics IR, but execution reports that no graphics backend is active.

### Verification

- Core build completed with GCC 14.2.0 and `ORBIT_BUILD_FULL_RUNTIME=OFF`.
- All 12 CTest targets passed.
- `orbitc ir` successfully lowered and verified `app_window_demo.orb`, `graphics_basic.orb`, `og3d_cube.orb`, `og3d_depth_demo.orb` and `og3d_animation_075.orb`.
- Runtime graphics dispatch is covered with a mock typed graphics device.
- SDL window creation/rendering was not exercised in this headless core build. Windows/MSYS2 UCRT64 full-runtime verification remains required.

### Not included

The legacy global `og_init` / `og_*` drawing API and `og3d_asset.*` asset-management calls are not yet lowered to native IR. Native machine-code emission, object generation and linking remain separate unfinished backend work.
