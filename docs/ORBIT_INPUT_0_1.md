# ORBIT INPUT 0.1

ORBIT INPUT 0.1 adds keyboard and mouse state queries for windows created by `og_window.create`.
All calls use the window handle as the first argument. Call `og_window.poll(window)` once per frame before querying input; this pumps SDL events and refreshes edge-triggered input.

## Keyboard

- `og_input.key_down(window, "W") -> bool` — true while a key is held.
- `og_input.key_pressed(window, "Space") -> bool` — true on the frame the key-down event is received (auto-repeat is ignored).

Key names are SDL scancode names, e.g. `W`, `A`, `Escape`, `Space`, `Left`, `Right`, `Up`, `Down`, `Enter`.

## Mouse

- `og_input.mouse_x(window) -> int` — cursor X coordinate relative to the focused window.
- `og_input.mouse_y(window) -> int` — cursor Y coordinate relative to the focused window.
- `og_input.mouse_down(window, button) -> bool` — true while a button is held.
- `og_input.mouse_pressed(window, button) -> bool` — true on the frame a button-down event is received.

Button numbers: `1` left, `2` middle, `3` right; `4` and `5` are additional buttons where supported.

## Frame pattern

```orb
let window: int = og_window.create("Input demo", 800, 600);
while (og_window.poll(window)) {
    if (og_input.key_down(window, "Escape")) { break; }
    if (og_input.key_down(window, "W")) { /* update game state */ }
    let mouse_x: int = og_input.mouse_x(window);
    let mouse_y: int = og_input.mouse_y(window);
    og_window.clear(window, 12, 18, 32);
    og_window.present(window);
    og_window.delay(16);
}
og_window.close(window);
```

See `examples/input_demo_077.orb` for a complete movement example.

## Notes

- `key_pressed` and `mouse_pressed` are edge-triggered and should be queried after `og_window.poll`.
- The initial implementation exposes polling state, not text input/IME, controller input, wheel events, or per-key release events.
- Input is associated with the specified ORBIT window handle. Invalid/closed handles and unknown key names produce runtime diagnostics.


## ORBIT UI 0.1 (REV10)

`stdlib/ui.orb` provides immediate-mode widgets for windows created by `og_window.create`. Import it with `import ui;`. Available functions are `ui_label`, `ui_panel`, `ui_button`, `ui_checkbox`, and `ui_progress`. Draw them after `og_window.clear` and before `og_window.present`. `ui_button` and `ui_checkbox` use the mouse edge state, so call `og_window.poll` once per frame. Text is rendered with SDL3 debug text (ASCII-oriented, fixed-size glyphs). See `examples/ui_demo.orb`.

`og_window.text(window, x, y, text, red, green, blue)` draws text in the same window renderer as `og_window.rect`.
