# ORBIT LANG 0.7.12-dev — REV6 Core Expansion

REV6 advances the internal ORBIT LANG CORE from 0.7.10 to 0.7.11 without changing the public language release number `0.7.12-dev`.

## Implemented in this revision

- UTF-8-aware simple case conversion for ASCII, Latin-1, Greek and Cyrillic in `upper` and `lower`.
- Unicode-aware leading/trailing whitespace handling through `trim_start`, `trim_end` and the expanded `trim`.
- `last_index_of` for strings and arrays, with code-point indexing for strings.
- String classifiers: `is_ascii`, `is_alpha`, `is_digit`, `is_alnum` and `is_whitespace`.
- Regression coverage for Russian text, Cyrillic case conversion, non-ASCII whitespace, reverse search, array reverse search and classifier behaviour.

## Deliberate non-goals

- No new reserved grammar keywords in REV6. New capabilities are exposed as built-ins to avoid breaking identifiers or destabilising parsing before the IDE tooling API exists.
- Unicode casing/classification is a documented practical subset, not a claim of complete Unicode database support.
- No module/import resolver is introduced in REV6; that is the next major foundation milestone.

## 0.8.0 preparation

REV6 hardens the language-facing core. REV7 is planned for actual module/import resolution; REV8 for AST/tooling APIs, structured diagnostics and formatting; later revisions add editor UI primitives, debugging and project build/package workflows.
