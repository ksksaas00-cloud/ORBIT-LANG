# ORBIT GRAPHICS 0.2 in ORBIT LANG

OG 0.2 is bundled in `libs/ORBIT_GRAPHICS`. Existing OG 0.1 calls remain valid. All drawing colors are integer channels in the 0..255 range.

## Window and frame
- `og_init(title, width, height)`
- `og_shutdown()`, `og_is_open()`, `og_poll()`, `og_present()`
- `og_delay(milliseconds)`, `og_width()`, `og_height()`, `og_time_ms()`, `og_last_error()`

## RGB geometry
- `og_clear(r, g, b)`
- `og_pixel(x, y, r, g, b)`
- `og_line(x1, y1, x2, y2, r, g, b)`
- `og_rect(x, y, width, height, r, g, b)` and `og_fill_rect(...)`
- `og_frame(x, y, width, height, thickness, r, g, b)`
- `og_circle(cx, cy, radius, r, g, b)` and `og_fill_circle(...)`
- `og_ellipse(cx, cy, radius_x, radius_y, r, g, b)` and `og_fill_ellipse(...)`
- `og_triangle(x1, y1, x2, y2, x3, y3, r, g, b)` and `og_fill_triangle(...)`
- `og_text(x, y, text, r, g, b, scale)`

## RGBA
The matching `_rgba` functions accept alpha 0..255 as the final color channel. Examples: `og_rect_rgba(x, y, w, h, r, g, b, a)`, `og_fill_circle_rgba(cx, cy, radius, r, g, b, a)`, and `og_text_rgba(x, y, text, r, g, b, a, scale)`. Alpha 0 is transparent; 255 is opaque. Drawing uses SDL renderer alpha blending.

## Example
Run `examples/graphics_02_demo.orb` from ORBIT TERMINAL with `check` and `run`.
