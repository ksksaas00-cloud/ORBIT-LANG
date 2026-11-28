# ORBIT LANG 0.7.12-dev — REV7 filesystem and path APIs

REV7 extends the existing filesystem support in ORBIT LANG CORE 0.7.12. The language release remains `0.7.12-dev`.

## Directory and file inspection

- `is_file(path) -> bool` — true when the path identifies a regular file.
- `list_dir(path) -> array` — returns entry names (not full paths), sorted lexically for deterministic output. It does not recurse into subdirectories.
- `read_lines(path) -> array` — reads a UTF-8/text file as an array of lines. LF and CRLF are accepted; a final line terminator does not create an extra empty element.
- `write_lines(path, lines) -> bool` — writes an array containing only strings, one line per element, with LF line endings. A trailing LF is written after the last element.

Existing `file_exists`, `file_size`, `read_text`, `write_text`, `append_text`, `file_delete`, `make_dir`, `is_dir` and `current_dir` remain available.

## Path operations

- `path_join(base, child) -> string` — joins two path components and applies lexical normalization. An absolute child follows the platform filesystem path rules.
- `path_absolute(path) -> string` — resolves a path against the current working directory and normalizes it; it does not require the target to exist.
- `path_normalize(path) -> string` — lexical normalization only; it does not access the filesystem.
- `path_filename(path) -> string` — final path component.
- `path_stem(path) -> string` — filename without its final extension.
- `path_extension(path) -> string` — final extension, including the leading dot when present.
- `path_parent(path) -> string` — parent path.
- `path_is_absolute(path) -> bool` — checks whether a path is absolute on the current platform.

## File operations

- `copy_file(source, destination) -> bool` — copies one file. It does not overwrite an existing destination.
- `rename_path(source, destination) -> bool` — renames or moves a filesystem path according to platform filesystem rules.

## Behaviour and safety notes

- Paths are interpreted relative to `current_dir()` unless absolute.
- These functions access the host filesystem with the permissions of the running process. Use deliberate paths in applications; avoid passing untrusted path strings to write, copy, rename or delete operations.
- `file_delete` removes one file or an empty directory; it is not recursive.
- `list_dir` is non-recursive and returns names only.
- Text APIs preserve UTF-8 bytes. `read_lines` removes the CR in CRLF line endings; it does not perform Unicode normalization.
- Filesystem errors are reported as runtime errors. `copy_file` reports an error if the destination already exists.

## Example

Run `check examples/filesystem_rev7.orb`, then `run examples/filesystem_rev7.orb` from ORBIT TERMINAL. The example creates a temporary `rev7_demo` directory and removes the files and empty directories it creates.
