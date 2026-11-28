# ORBIT LANG 0.7.12-dev — REV6

## ORBIT LANG CORE 0.7.11

- Added `trim_start` and `trim_end` with Unicode whitespace handling.
- Extended `trim` to recognise common Unicode whitespace code points.
- Added `last_index_of` for strings and arrays; string results use UTF-8 code-point indexes.
- Added `is_ascii`, `is_alpha`, `is_digit`, `is_alnum` and `is_whitespace`.
- Upgraded `upper` / `lower` from byte-wise ASCII conversion to UTF-8-aware simple mappings for ASCII, Latin-1, Greek and Cyrillic, including Ё/ё.
- Updated ORBIT TERMINAL and CLI version information to report ORBIT LANG CORE 0.7.11.
- Added regression tests and documented the supported Unicode subset.

## Compatibility

The ORBIT LANG release remains `0.7.12-dev`. No grammar keywords were added, and existing REV5 source syntax and built-ins remain supported.
