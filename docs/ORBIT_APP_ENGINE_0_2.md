# ORBIT APP ENGINE 0.2 — Window API

ORBIT APP ENGINE 0.2 adds a namespaced window API to ORBIT LANG. The existing `.oapp` package format and terminal package commands remain unchanged. Window rendering is backed by the existing SDL3 `GraphicsRuntime`.

## Window handle

`og_window.create(title, width, height)` creates a resizable SDL3 window and returns an integer handle. Pass that handle to every other `og_window` function. Multiple handles can exist at once.

## API

| Function | Arguments | Result |
|---|---|---|
| `og_window.create` | title, width, height | integer handle |
| `og_window.clear` | window, red, green, blue | int status |
| `og_window.rect` | window, x, y, width, height, red, green, blue | int status |
| `og_window.present` | window | int status |
| `og_window.poll` | window | bool |
| `og_window.is_open` | window | bool |
| `og_window.close` | window | int status |
| `og_window.set_title` | window, title | int status |
| `og_window.set_size` | window, width, height | int status |
| `og_window.delay` | milliseconds | int status |

`poll` processes pending SDL events and returns false after the window receives a close request. `is_open` currently has the same event-polling behavior. RGB channels are clamped to 0–255. Window dimensions must be between 1 and 16384. Runtime errors are reported through the normal ORBIT diagnostics.

## Example

```orb
fn main() -> int {
    let window: int = og_window.create("ORBIT APP", 900, 600);

    while (og_window.poll(window)) {
        og_window.clear(window, 12, 18, 32);
        og_window.rect(window, 100, 100, 220, 120, 35, 140, 255);
        og_window.present(window);
        og_window.delay(16);
    }

    og_window.close(window);
    return 0;
}
```

The older `gfx_window`, `gfx_clear`, `gfx_rect`, `gfx_present`, `gfx_poll`, `gfx_close`, and `gfx_delay` functions remain available for compatibility.

This milestone provides window creation and basic drawing/event lifecycle. It does not yet provide native widgets, menus, text input controls, independent processes, or per-app sandboxing.


## Input

ORBIT INPUT 0.2 extends `og_window.*` windows with keyboard, mouse, and event-based UTF-8 text input. See `ORBIT_INPUT_0_1.md` for the original keyboard/mouse API and `ORBIT_INPUT_0_2.md` for text input.

## Application working directory (0.7.12 REV3)

When an application is started with `app run <id>` (or the built-in `ai` app command), ORBIT TERMINAL temporarily switches the process working directory to that application's package directory. Relative paths in the application therefore resolve from the package root:

- `og3d_asset.Load("assets/wall.orbasset")`
- `read_text("levels/level1.orbdata")`
- `write_text("saves/progress.orbdata", data)`

The terminal restores its previous working directory after the application returns. This is a path-resolution convenience, not a security sandbox: application code can still address other filesystem locations if the host process has permission. Running a source file directly with `run <path>` does not change the working directory.

### REV10 text primitive

`og_window.text(window, x, y, text, red, green, blue)` draws text through the same SDL renderer used by `og_window.rect`. It currently uses SDL3's debug font: ASCII glyphs at a fixed 8x8 size, without wrapping. This is a lightweight bootstrap for ORBIT UI widgets, not the final production text engine.
