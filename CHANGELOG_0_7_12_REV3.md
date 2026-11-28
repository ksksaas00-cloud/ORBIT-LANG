# ORBIT LANG 0.7.12-dev — REV3

## ORBIT APP ENGINE: package-relative working directory

- `app run <id>` now executes the entry file with the application package directory as the process working directory.
- The built-in `ai` application command uses the same behaviour.
- Relative asset and data paths now resolve naturally from the app package root, e.g. `assets/wall.orbasset` and `levels/level1.orbdata`.
- The terminal restores its original working directory after the app returns. A scope guard also restores it if execution exits unexpectedly through stack unwinding.
- Asset-open diagnostics now include the path that could not be opened.

## Tests

- Added a terminal integration regression test that runs a temporary app, validates an asset using a package-relative path, checks the app working directory, and verifies that the terminal directory is restored.
