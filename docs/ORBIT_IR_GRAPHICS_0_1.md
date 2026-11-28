# ORBIT IR Graphics 0.1 — REV7

## Design

Graphics operations are first-class typed IR instructions. Source calls are resolved during AST-to-IR lowering and become dedicated opcodes such as `graphics.window.create`, `graphics.input.key_down` and `graphics.3d.cube`.

There is no dynamic symbol lookup and no generic external-call bridge in this path. The IR verifier checks argument count, scalar types and result types before execution. Numeric 3D coordinates accept either `int` or `float`; window handles and RGB channels are integer values.

## Runtime boundary

`orbit::ir::GraphicsDevice` is a typed platform-device contract. The IR interpreter dispatches each graphics opcode to a matching method. `GraphicsRuntime` implements this contract using the existing SDL3 window, renderer, input and 3D code.

This keeps responsibilities separated:

1. Source language calls express graphics intent.
2. Lowering creates native graphics IR instructions.
3. The IR verifier validates their typed contract.
4. The IR interpreter executes the instruction semantics.
5. The platform graphics device performs window-system and rasterization work.

The graphics device is a platform backend, not a user-extensible host-function registry.

## Implemented source surface

- `og_window.create`, `clear`, `rect`, `text`, `present`, `poll`, `is_open`, `close`, `set_title`, `set_size`, `delay`.
- `og_input.key_down`, `key_pressed`, `text_input`, `mouse_x`, `mouse_y`, `mouse_down`, `mouse_pressed`.
- `og3d.camera`, `line`, `cube`, `solid_cube`, `triangle`, `set_render_distance`, `set_wireframe`, `set_vsync`, `set_fps_limit`.
- Legacy aliases: `gfx_window`, `gfx_clear`, `gfx_rect`, `gfx_present`, `gfx_poll`, `gfx_close`, `gfx_delay`.

## Limitations

The global `og_init` / `og_*` drawing API and `og3d_asset.*` asset calls are not included in this first native graphics IR stage. The SDL-backed execution path requires a full-runtime build. The headless compiler-core build can lower and verify graphics IR but cannot open a window. Machine IR and native executable emission do not yet support graphics instructions.
