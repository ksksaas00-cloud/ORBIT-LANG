# ORBIT standard library: math

Built-in mathematical functions in ORBIT LANG 0.7.12-dev REV5:

- `abs(number)`, `sqrt(number)`, `pow(base, exponent)`
- `floor(number)`, `ceil(number)`, `round(number)`
- `min(a, b)`, `max(a, b)`, `clamp(value, low, high)`
- `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)` — angles are in radians
- `log(number)` (natural logarithm), `log10(number)`, `exp(number)`, `hypot(x, y)`
- `radians(degrees)`, `degrees(radians)`
- `lerp(a, b, t)`, `map_range(value, in_min, in_max, out_min, out_max)`
- `random_int(minimum, maximum)`, `random_float(minimum, maximum)`
- `sign`, `is_even`, `is_odd`, `is_finite`, `is_nan`, `is_infinite`

New REV5 math functions reject invalid domains and non-finite results with runtime diagnostics. `pow` retains IEEE floating-point results so `is_nan` and `is_infinite` can classify its output.
