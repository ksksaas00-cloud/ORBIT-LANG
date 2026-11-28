# REV5 verification record

This record distinguishes source-level tests from a full native graphics build.

## Passed in the development container

- Core interpreter/parser/semantic regression suite: passed when compiled with `-Wall -Wextra -Wpedantic` and assertions enabled. The SDL-facing `GraphicsRuntime` and legacy OG calls were linked to a test-only no-render stub; this validates language/runtime logic but not real SDL rendering.
- ORBIT APP ENGINE unit tests: passed.
- ORBIT ASSET ENGINE unit tests: passed.
- CLI examples `strings_collections_rev5.orb` and `math_rev5.orb`: syntax/semantic checks passed and outputs matched the expected behaviour.
- Optional Clang 17 libFuzzer target: CMake configure/build passed; 20,000 fuzz iterations over lexer, parser and semantic analyzer completed without a sanitizer report.
- Source archive: checked with `unzip -t` after packaging.

## Not claimed as tested here

- A full MinGW/Windows CMake build linked against the real SDL3 library.
- Actual SDL window creation, input, 2D/3D rendering, GPU resource behaviour, or the user's `ORBIT_MAZE_3D` application.
- Exhaustive absence of bugs. Fuzzing is a way to discover defects, not a proof that none remain. The current fuzzer targets lexing, parsing and semantic analysis; it does not execute arbitrary programs in the runtime.

## Windows verification

Run from MSYS2 UCRT64 after extracting the archive:

```bash
cmake -S . -B build_rev5 -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build_rev5 -j4
ctest --test-dir build_rev5 --output-on-failure
```

Then run both REV5 examples and the existing graphics / asset demos. Copy the existing `apps/ORBIT_MAZE_3D` package into the REV5 source tree before launching it with `app run ORBIT_MAZE_3D`.
