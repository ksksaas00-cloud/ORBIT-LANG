# ORBIT LANG 0.7.12-dev — REV7

## ORBIT LANG CORE 0.7.12

REV7 continues the core expansion started in REV6 and extends the existing filesystem API.

### Added

- `is_file` for regular-file checks.
- `list_dir` for deterministic, sorted, non-recursive directory listings.
- `read_lines` and `write_lines` for text files represented as arrays of strings.
- Path helpers: `path_join`, `path_absolute`, `path_normalize`, `path_filename`, `path_stem`, `path_extension`, `path_parent`, `path_is_absolute`.
- `copy_file` without destination overwrite and `rename_path` for moving/renaming paths.
- Regression coverage for UTF-8 line content, directory listing, path decomposition, copying and renaming.
- `examples/filesystem_rev7.orb` and `docs/REV7_FILESYSTEM_AND_PATHS.md`.

### Compatibility

- ORBIT LANG remains `0.7.12-dev`.
- ORBIT LANG CORE advances from `0.7.11` to `0.7.12`.
- REV6 string APIs and earlier language features remain available.
- No grammar keywords or syntax changes are introduced.
