# ORBIT LANG 0.7.2 standard runtime

## Math and conversion
`abs`, `sqrt`, `pow`, `floor`, `ceil`, `round`, `min`, `max`, `clamp`, `random_int`, `random_float`, `to_int`, `to_float`, `to_string`, `str`.

## Strings and values
`len`, `upper`, `lower`, `trim`, `trim_start`, `trim_end`, `reverse`, `contains`, `starts_with`, `ends_with`, `replace`, `index_of`, `last_index_of`, `count`, `repeat`, `substring`, `char_at`, `split`, `join`, `pad_left`, `pad_right`, `type_of`, `is_number`, `is_string`, `is_bool`, `is_empty`, `is_ascii`, `is_alpha`, `is_digit`, `is_alnum`, `is_whitespace`.

## Files and time
`file_exists`, `read_text`, `write_text`, `append_text`, `current_dir`, `clock_ms`, `sleep_ms`.

## JSON and local HTTP
`json_escape`, `json_get_string`, `http_get`, `http_post`. HTTP is currently implemented for Windows using WinHTTP and is restricted to loopback hosts (`localhost`, `127.0.0.1`, `::1`). The current JSON helper is intentionally lightweight and does not replace a full JSON parser.

## 0.7.12-dev REV5 additions

The current REV5 build adds UTF-8-aware string indexing and reversal, `substring`, `char_at`, `split`, `join`, `array_slice`, `array_concat`, array-aware `reverse`, expanded radian-based math functions, and `is_nan` / `is_infinite`. See `docs/REV5_RUNTIME_LANGUAGE_EXPANSION.md`.

## 0.7.12-dev REV6 / ORBIT LANG CORE 0.7.11

REV6 adds Unicode-aware trimming and simple case conversion for common Latin, Greek and Cyrillic ranges, reverse search, and string/character classifiers. See `docs/LANGUAGE_CORE_0_7_11.md`.

## 0.7.12-dev REV7 / ORBIT LANG CORE 0.7.12

Filesystem and path additions: `is_file`, `list_dir`, `read_lines`, `write_lines`, `path_join`, `path_absolute`, `path_normalize`, `path_filename`, `path_stem`, `path_extension`, `path_parent`, `path_is_absolute`, `copy_file`, and `rename_path`. See `docs/REV7_FILESYSTEM_AND_PATHS.md`.
