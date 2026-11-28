# ORBIT LANG 0.7 standard built-ins

## Math

- `abs(number)` — absolute value; preserves integer results for integer input
- `sqrt(number)` — square root; negative input is a runtime error
- `pow(base, exponent)` — exponentiation
- `floor(number)`, `ceil(number)`, `round(number)` — integer rounding
- `min(a, b)`, `max(a, b)` — numeric minimum and maximum
- `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)` — radian-based trigonometry
- `log`, `log10`, `exp`, `hypot`, `radians`, `degrees`
- `clamp`, `lerp`, `map_range`, `random_int`, `random_float`, `sign`
- `is_finite`, `is_nan`, `is_infinite`, `is_even`, `is_odd`

## Strings

- `len(text)` — UTF-8 code-point count (arrays return element count)
- `upper(text)`, `lower(text)` — ASCII case conversion
- `trim`, `reverse`, `substring`, `char_at`, `index_of`, `count`
- `contains`, `starts_with`, `ends_with`, `replace`, `repeat`
- `split`, `join`, `pad_left`, `pad_right`

REV5 string indexing and reversal operate on UTF-8 code points, not grapheme clusters. Malformed UTF-8 bytes are treated as individual bytes. Full Unicode case conversion is not implemented.

## Conversion and timing

- `to_int(value)` — convert a numeric value or integer string
- `to_float(value)` — convert a numeric value or floating-point string
- `to_string(value)` — convert a scalar to text
- `clock_ms()` — monotonic millisecond counter suitable for measuring elapsed time; it is not a calendar clock

## User-defined commands

`command name(parameters) { ... }` is an alias for `fn name(parameters) { ... }`. Commands are normal user-defined functions and follow the same type checking and return rules.
