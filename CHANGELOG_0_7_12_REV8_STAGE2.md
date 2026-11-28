# ORBIT LANG 0.7.12-dev — REV8 Stage 2

## Added
- `match (value) { pattern => { ... } }` statement.
- Integer and string literal patterns.
- `_` default pattern.
- Duplicate pattern, default-order, and selector/pattern type checks.
- Independent lexical scope for each arm.
- Runtime selection executes only the first matching arm.

## Compatibility
- Existing C-style `for` and REV8 `for-in` remain supported.
- A match without a matching arm and without `_` performs no action.

## Not included in Stage 2
- Range, boolean, enum, guarded, or expression-valued patterns.
