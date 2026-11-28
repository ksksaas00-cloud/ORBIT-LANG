# ORBIT LANG 0.7.0-dev

## Initial development milestone

- Added `command` as an alias for user-defined `fn` declarations.
- Added standard built-ins: `abs`, `sqrt`, `pow`, `floor`, `ceil`, `round`, `min`, `max`, `len`, `upper`, `lower`, `contains`, `starts_with`, `ends_with`, `replace`, `to_int`, `to_float`, `to_string`, `random_int`, and `clock_ms`.
- Added ORBIT TERMINAL 0.1 with command prompt, help/version, directory navigation, file listing, file creation/editor, append mode, project scaffolding, run/check/tokens, and one-line expression evaluation.
- Integrated ORBIT GRAPHICS 0.1 from the 0.6.1 integration patch.

This is an early development build. The terminal's `eval` command evaluates one expression in a fresh temporary program; it does not yet preserve variables between prompt entries. The animation engine, richer persistent REPL, full file APIs inside `.orb` programs, and graphical editor are not yet implemented.


## ORBIT GRAPHICS 0.2 integration
- Added circle, filled circle, ellipse, filled ellipse, triangle and filled triangle drawing.
- Added explicit filled rectangle alias.
- Added RGBA drawing variants with alpha blending.
- Preserved OG 0.1 RGB API signatures.
- Added `examples/graphics_02_demo.orb`.
