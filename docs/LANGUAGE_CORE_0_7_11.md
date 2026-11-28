# ORBIT LANG CORE 0.7.11

ORBIT LANG remains at `0.7.12-dev`; CORE 0.7.11 is the internal language-core revision introduced in REV6.

## String API additions

- `trim_start(text)` removes leading Unicode whitespace.
- `trim_end(text)` removes trailing Unicode whitespace.
- `last_index_of(text, needle)` returns the zero-based Unicode code-point index of the last match, or `-1`. For an empty needle it returns the string's code-point length.
- `last_index_of(array, value)` returns the last matching array index or `-1`.

Existing `trim`, `upper`, `lower`, `contains`, `starts_with`, `ends_with`, `replace`, `count`, `repeat`, `substring`, `char_at`, `split`, `join`, `index_of`, `pad_left` and `pad_right` remain available.

## Character and string classification

The following functions return `bool` and accept one string:

- `is_ascii(text)` — true when every byte is ASCII; the empty string is ASCII.
- `is_alpha(text)` — true when the non-empty string consists entirely of recognised letters.
- `is_digit(text)` — true when the non-empty string consists entirely of recognised decimal digits.
- `is_alnum(text)` — true when the non-empty string consists entirely of recognised letters or decimal digits.
- `is_whitespace(text)` — true when the non-empty string consists entirely of recognised Unicode whitespace code points.

The current character classifier covers ASCII, common Latin, Greek and Cyrillic letters, plus ASCII, Arabic-Indic, Extended Arabic-Indic and Devanagari decimal digits. It is not a complete Unicode Character Database implementation.

## Unicode case conversion

`upper(text)` and `lower(text)` now decode valid UTF-8 code points before mapping supported characters. The current simple mappings cover ASCII, Latin-1, Greek and Cyrillic, including `Ё` / `ё`. Other code points are preserved unchanged. This is not full Unicode case folding, locale-sensitive casing, or multi-code-point casing (for example, language-specific expansions).

## Whitespace

`trim`, `trim_start` and `trim_end` recognise ASCII whitespace, no-break space, the common Unicode space separators, line separator and paragraph separator. Malformed UTF-8 bytes are preserved and are not treated as Unicode whitespace.

## Compatibility

No grammar or reserved keyword changes are made in REV6. All additions are ordinary built-in function names, so existing identifiers and source syntax remain compatible. The module/import system, AST API and formatter remain separate pre-0.8 milestones.
