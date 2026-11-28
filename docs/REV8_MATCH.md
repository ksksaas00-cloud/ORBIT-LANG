# ORBIT LANG REV8 — match statements

## Supported syntax

```orbit
match (value) {
    1 => { print("one"); }
    2 => { print("two"); }
    "ready" => { print("ready"); }
    _ => { print("other"); }
}
```

- Match values are `int` or `string`.
- Patterns are integer literals, string literals, or `_`.
- `_` is optional and, when present, must be the final arm.
- Duplicate patterns and duplicate default arms are rejected.
- Each arm body is a block and receives its own lexical scope.
- If no arm matches and `_` is absent, the match statement does nothing.
- Existing `if`, `for`, `for-in`, and other statements remain unchanged.

REV8 Stage 2 intentionally does not yet include ranges, booleans, enum patterns, guards, or expression-valued match arms.
