# ORBIT standard library: strings

- `len(text)` — UTF-8 code-point count (arrays still report element count)
- `upper(text)`, `lower(text)` — ASCII case conversion
- `trim(text)` — trims ASCII whitespace at both ends
- `reverse(text)` — reverses UTF-8 code points without corrupting multi-byte characters
- `substring(text, start, length)`, `char_at(text, index)` — zero-based code-point indexing
- `contains(text, part)`, `starts_with(text, prefix)`, `ends_with(text, suffix)`
- `replace(text, old, new)`, `index_of(text, needle)`, `count(text, needle)`
- `split(text, separator)`, `join(array, separator)`, `repeat(text, count)`
- `pad_left(text, width, fill)`, `pad_right(text, width, fill)` — width measured in code points
- `to_string(value)`, `str(value)` — convert values to text

Malformed UTF-8 byte sequences are treated as individual one-byte units. Code-point counting is not the same as grapheme-cluster counting; combining marks may count separately. Full Unicode case conversion is not implemented in REV5.
