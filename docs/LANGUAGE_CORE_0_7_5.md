# ORBIT LANG CORE 0.7.5

This release expands the language core while keeping existing 0.7.4 syntax and APIs source-compatible.

## Keywords

| Keyword | Meaning |
|---|---|
| `const` | Immutable variable declaration with an explicit constant-oriented spelling |
| `loop` | Repeats its body until `break`, `return`, or the runtime iteration guard |

Existing `let`, `var`, `if`, `else`, `while`, `for`, `break`, `continue`, `fn`, and `return` remain available. `let` and `const` are immutable; `var` is mutable.

## Numeric functions

- `sin1000(degrees)` / `cos1000(degrees)`: integer fixed-point results scaled by 1000. For example, `sin1000(90)` is `1000`. Angles are degrees.
- `lerp(a, b, t)`: linear interpolation; `t=0` returns `a`, `t=1` returns `b`.
- `map_range(value, input_min, input_max, output_min, output_max)`: maps a value from one numeric interval to another. The input interval must have nonzero width.
- `sign(value)`: returns -1, 0, or 1.
- `is_finite(value)`, `is_even(value)`, `is_odd(value)`: numeric checks. Parity checks use the integer conversion of the supplied value.

## Runtime checks

`assert(condition, message)` requires a boolean and a string. A false condition raises a runtime diagnostic containing the supplied message.

## String functions

- `count(text, part)` counts non-overlapping occurrences; an empty search string returns 0.
- `pad_left(text, width, fill)` and `pad_right(text, width, fill)` pad to a byte width using a repeating non-empty fill string.

## Filesystem functions

- `file_size(path)` returns the file size in bytes.
- `file_delete(path)` removes a file or empty directory and returns whether something was removed.
- `make_dir(path)` creates a directory path (including missing parents).
- `is_dir(path)` checks whether a path is a directory.

Filesystem functions operate relative to the process working directory unless an absolute path is supplied.

## Loop safety

`loop` and the existing `while`/`for` loops have a runtime ceiling of 1,000,000 iterations per loop execution to prevent an accidental unbounded run from locking the interpreter indefinitely. Use `break` to leave an intentional infinite loop.
