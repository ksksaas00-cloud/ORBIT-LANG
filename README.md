# ORBIT LANG 0.7.14-dev — REV9.4.2 IR Profiler & Performance Diagnostics

0.7.14 is the dedicated IR and native-backend preparation release. REV1 added typed PHI nodes, external-call declarations, intrinsic lowering, numeric casts and optimizer support. REV2 added conservative scalar alloca-to-SSA promotion with CFG analysis and PHI placement. REV3 added x86-64 Windows/Linux target descriptions, ABI metadata, scalar data-layout contracts and backend-readiness checking. REV4 added the first scalar Machine IR, PHI elimination, CFG liveness, conservative live intervals and target-aware linear-scan register allocation. REV5 improves array/struct IR typing and adds call-form array reads and typed text/file intrinsics. REV6 adds the independent ORBIT IR runtime and `orbitc run-ir`. REV7 added first-class native graphics instructions for windows, 2D drawing, input and core 3D operations. REV8 extends the independent IR runtime with the ORBIT ASSET ENGINE 0.1 API, including mesh creation/editing, clone/clear, validated .orbasset save/load, instance transforms/visibility and triangle submission through the typed graphics backend. Runtime parity remains an incremental compatibility target; see the REV8 matrix below. The 0.7.13 stabilization line remains the compatibility baseline.

The previous 0.7.12 development line and its REV14.2 IR feature expansion are retained below as historical implementation notes.

REV10 adds the public token-backed AST inspection API, JSON AST output (`orbitc ast`), source formatting (`orbitc format`), structured diagnostics and ORBIT UI 0.1 immediate-mode widgets. REV9 adds dependency-first source-module loading for `import module.path;`, duplicate-import suppression, cycle detection, project/module/stdlib search paths, and source-aware diagnostics.

REV3: `app run <id>` now uses the application package as its working directory, allowing package-relative asset and data paths. The terminal working directory is restored after the app exits.

ORBIT LANG 0.7.12-dev builds on the 0.7.11 graphics stage and adds ORBIT ASSET ENGINE 0.1: reusable triangle meshes, validated .orbasset files, instance transforms and depth-tested rendering.


## REV9.2 capability status (important)

The language interpreter and compiler IR are separate execution paths. A feature marked Interpreter does not automatically work in IR or Machine IR.

| Feature | Source Interpreter | ORBIT IR lowering + runtime | Machine IR 0.1 |
|---|---:|---:|---:|
| Integer/float arithmetic, comparisons, branches | Yes | Yes | Scalar subset only |
| `print(value)` | Yes | Yes (`intrinsic.call @print` + `run-ir`) | Not supported |
| `sin`, `cos`, `floor` and other listed math intrinsics | Yes | Yes (`run-ir`) | Not supported yet |
| `to_int`, `to_float` | Yes | Yes (`run-ir`) | Not supported yet |
| `to_string` (scalar) | Yes | Yes (`intrinsic.call @to_string` + `run-ir`) | Not supported |
| `write_text(path, contents)` | Yes | Yes (`intrinsic.call @write_text` + `run-ir`) | Not supported |
| REV9.1 string, array, filesystem, path, time and random helpers | Yes | Yes (`examples/rev9_runtime_parity.orb`) | Not supported |
| REV9.2 Unicode strings, type/value classifiers, JSON string helpers, conversions and assertions | Yes | Yes (`examples/rev9_2_runtime_parity.orb`) | Not supported |
| REV9.2 array slice/concat/sort/find/map/filter | Yes | Yes; map/filter call user functions through the IR function table | Not supported |
| Array literal, `arr[i]`, `get(arr, i)`, `set(arr,i,v)`, `for-in` | Yes | Yes for typed arrays | Not supported |
| Struct construction/field access | Yes | Yes for declared fields; array field types infer from concrete initializer | Not supported |
| User-defined function calls | Yes | Yes (`call` + `run-ir`) | Not supported yet |
| `og_window.*`, `og_input.*`, `og3d.*` | Yes | Typed native graphics IR; requires full graphics backend at runtime | Not supported |
| `og3d_asset.*` | Yes | Lowering + IR runtime for all Asset Engine 0.1 operations; Draw requires graphics backend | Not supported |
| External/FFI calls | Runtime/module-specific | Typed declarations verified; runtime host bridge not implemented | Not supported |
| Empty `[]` literal | Interpreter type inference may leave it unknown | Rejected with an explicit element-type diagnostic | Not supported |

`array<T>` source syntax, indexed `for-in`, string interpolation, external-call execution and native code/object emission are **not implemented in REV7**. The legacy global `og_init` / `og_*` drawing API is not yet lowered to IR. Several general-purpose language built-ins, profiler/resource APIs, networking helpers and some standard-library behavior also remain outside IR parity. IR execution is available for the currently lowered subset through `orbitc run-ir`. Use a non-empty typed array literal as the current type anchor, for example `var heights = [0, 0, 0, 0];`.

The `write_text` IR intrinsic now executes in the IR runtime. This does not imply that a native executable can write files. `Machine IR` remains a restricted scalar/control-flow stage. Example-stage coverage is listed in `docs/REV5_EXAMPLES.md`; the focused regression is `examples/rev5_struct_array_ir.orb`.

## Included components

- **0.7.8 foundation audit** — package entry paths are checked after filesystem canonicalization to prevent symlink escapes. See `docs/AUDIT_0_7_8.md`.
- **0.7.9 Lexer / Parser** — recursive-descent syntax validation, operator precedence, calls, arrays, structure initializers, and improved error recovery. See `docs/LEXER_PARSER_0_7_9.md`.
- **0.7.10 Semantic Analyzer** — delimiter-aware expression and call-argument analysis, including structure/array literals and reliable function return-type checks. See `docs/SEMANTIC_ANALYZER_0_7_10.md`.

- **ORBIT LANG CORE 0.7.14** — lexer, parser, semantic analyzer and interpreter; functions, control flow, constants, arrays, structures and enumerations.
- **REV9 Module System** — dependency-first `import module.path;` loading, one-time module loading, cycle detection, project search paths and source-aware diagnostics. Nested entry files now resolve project-level `stdlib/` and `modules/` directories. Modules currently share the global declaration namespace.
- **REV10 Tooling** — public token-backed AST API, JSON AST output (`ast`), conservative source formatting (`format`) and structured JSON diagnostics (`diagnostics`). See `docs/REV10_AST_FORMAT_DIAGNOSTICS.md`.
- **ORBIT UI 0.1** — immediate-mode labels, panels, buttons, checkboxes and progress bars through `import ui;`. See `docs/ORBIT_INPUT_0_1.md` and `examples/ui_demo.orb`.
- **ORBIT TERMINAL 0.5** — interactive shell, project/app commands, `run`, `check`, `tokens`, `ast`, `format`, `diagnostics`, `eval` and file navigation.
- **ORBIT APP ENGINE 0.2** — `.oapp` package manager and namespaced multi-window API `og_window.*`.
- **ORBIT GRAPHICS 0.2** — SDL3-backed 2D drawing API `og_*`.
- **ORBIT GRAPHICS 3D 0.2** — filled triangles and cubes, per-window Z-buffer, clipping and renderer controls through `og3d.*`. See `docs/ORBIT_GRAPHICS_3D_0_2.md`.
- **ORBIT ASSET ENGINE 0.1** — mesh assets, `.orbasset` v1 validation, save/load, clone/edit/reset operations, mesh inspection, reusable instances, transforms and rendering through `og3d_asset.*`. See `docs/ORBIT_ASSET_ENGINE_0_1.md`.
- **ORBIT INPUT 0.2** — SDL3 keyboard/mouse state plus event-based UTF-8 text input through `og_input.*`. See `docs/ORBIT_INPUT_0_2.md`.
- **ORBIT IR 0.4** — typed CFG IR, explicit PHI nodes, edge-aware verifier, external function signatures, intrinsic calls, numeric casts, optimizer 0.2, and scalar alloca-to-SSA promotion. See `docs/ORBIT_IR_0_4.md` and the historical 0.3 documentation.
- **ORBIT Backend Foundation 0.2 / Machine IR 0.1** — x86-64 Windows COFF and Linux ELF target descriptions, Microsoft x64 / System V AMD64 ABI metadata, scalar readiness checks, Machine IR lowering, PHI elimination, liveness, and linear-scan register allocation with spill slots. Native machine code and object files are not emitted yet. See `docs/ORBIT_BACKEND_REV3.md` and `CHANGELOG_0_7_14_REV4.md`.
- **ORBIT STUDIO 0.2** — editable source buffer, caret navigation, save/reload and bottom-panel views. See `docs/ORBIT_STUDIO_0_2.md`.
- **Standard library** — math, strings, files, timing, JSON helpers and local HTTP support.

## 0.7.14-dev REV9.2 — Runtime parity expansion

REV9.2 adds Unicode-aware upper/lower/trim, string slicing, type and value classifiers, JSON escaping/string extraction, string/numeric conversions, assertions, numeric range mapping, array slice/concat/sort/find and callback-driven array map/filter. The IR callback path invokes user-defined IR functions directly; it does not call back into the source Interpreter. `examples/rev9_2_runtime_parity.orb` is executed through both `orbitc run` and `orbitc run-ir`; stdout is compared byte-for-byte. See `CHANGELOG_0_7_14_REV9_2.md` and `docs/ORBIT_IR_RUNTIME_REV9_2.md`.


## 0.7.14-dev REV9.1 — Runtime parity foundation

REV9.1 added the first independent IR implementations of common string, array, filesystem, path, timing and random helpers. Its original regression remains at `examples/rev9_runtime_parity.orb`; details are in `CHANGELOG_0_7_14_REV9_STAGE1.md` and `docs/ORBIT_IR_RUNTIME_REV9_1.md`.

## 0.7.14-dev REV8 — Runtime parity expansion

REV8 lowers and executes the complete ORBIT ASSET ENGINE 0.1 method family through the IR intrinsic instruction path. Asset lifecycle, mesh editing, validation, persistence and instance transforms execute without invoking the source interpreter. `og3d_asset.Draw` submits transformed triangles to the active typed graphics device. The `examples/asset_ir_runtime.orb` regression covers save/load/validate, mesh creation, instance lifecycle and transforms. Full runtime parity remains in progress; this revision does not claim every source built-in or legacy global graphics call is supported.

## 0.7.14-dev REV7 — Native Graphics IR

REV7 adds typed, dedicated IR instructions for `og_window.*`, `og_input.*`, `og3d.*` and the legacy `gfx_*` window aliases. Window lifecycle, 2D drawing, input polling, camera setup and 3D primitives are lowered directly into native graphics opcodes and dispatched through a typed graphics-device backend. This is not a generic external-call bridge. The SDL3 backend remains responsible for OS windows and rasterization. See `docs/ORBIT_IR_GRAPHICS_0_1.md` and `CHANGELOG_0_7_14_REV7.md`.

## 0.7.14-dev REV6 — IR Runtime foundation

REV6 adds an independent interpreter for verified ORBIT IR and the `orbitc run-ir <file>` command. It executes CFG branches, PHIs, arithmetic, function calls, pointer-backed local storage, arrays, UTF-8 string indexing, structures, enums, math intrinsics, conversions and text I/O. The existing `orbitc run` path remains on the source interpreter. External calls and native code generation are not implemented. See `docs/ORBIT_IR_RUNTIME_0_1.md` and `CHANGELOG_0_7_14_REV6.md`.

## 0.7.14-dev REV1 — IR 0.4 foundation

REV1 adds the PHI data model and CFG-edge verifier, typed external declarations and `call.external`, intrinsic lowering for print/math/array push-pop, numeric casts, and optimizer support for scalar math and constant PHIs. Automatic SSA promotion is not yet implemented. See `CHANGELOG_0_7_14_REV1.md`, `docs/ORBIT_IR_0_4.md`, and `examples/ir_0714_rev1.orb`.

## 0.7.14-dev REV2/REV3 — SSA and Backend Foundation

REV2 adds CFG dominator analysis, dominance frontiers, scalar alloca promotion and PHI placement. REV3 defines explicit x86-64 target/ABI metadata and a conservative backend-readiness contract, with `targets`, `target-info` and `backend-check` CLI commands. The readiness check is not native code generation. See `CHANGELOG_0_7_14_REV2.md`, `CHANGELOG_0_7_14_REV3.md` and `docs/ORBIT_BACKEND_REV3.md`.

## 0.7.13-dev — Historical stabilization baseline

REV2 aligns the active CLI, Terminal and Studio revision labels and reports ORBIT LANG CORE 0.7.13 consistently. It adds interpreter regressions for struct field mutation and enum values returned from functions, plus an optimizer regression ensuring `field.set` is preserved. The audit remains in progress; see `CHANGELOG_0_7_13_REV1.md`, `CHANGELOG_0_7_13_REV2.md`, `CHANGELOG_0_7_13_REV3.md` and `docs/ORBIT_0713_AUDIT.md`.

## 0.7.13-dev REV3 — IR verifier hardening

REV3 validates named struct and enum references in aggregate fields, function signatures and instruction results, including nested array/pointer type encodings. Forward references between declared types remain valid. The change adds verifier regressions for missing struct/enum definitions and valid forward declarations. The stabilization audit remains in progress; see `CHANGELOG_0_7_13_REV3.md`, `docs/ORBIT_0713_AUDIT.md` and `docs/REV3_VERIFICATION.md`.

## 0.7.12-dev REV5 — Runtime & Language Expansion

REV5 adds UTF-8 code-point-aware string length/reversal/indexing, substring and character access, string split/join, non-mutating array slice/concat/reverse helpers, expanded mathematical functions, and numeric classification. It also adds an optional Clang/libFuzzer lexer/parser target. See `docs/REV5_RUNTIME_LANGUAGE_EXPANSION.md`, `docs/REV5_VERIFICATION.md`, and `CHANGELOG_0_7_12_REV5.md`.

## 0.7.12-dev REV6 — Core Expansion

REV6 advances ORBIT LANG CORE to 0.7.11 while keeping the language release at 0.7.12-dev. It adds Unicode-aware `upper` / `lower` mappings for ASCII, Latin-1, Greek and Cyrillic; Unicode whitespace trimming with `trim_start` and `trim_end`; reverse string/array search with `last_index_of`; and character/string classifiers `is_ascii`, `is_alpha`, `is_digit`, `is_alnum` and `is_whitespace`. Existing REV5 APIs remain available. Unicode case conversion is intentionally documented as a practical subset, not full Unicode case folding. See `docs/LANGUAGE_CORE_0_7_11.md` and `docs/REV6_CORE_EXPANSION.md`.

## 0.7.12-dev REV7 — Filesystem and Path Expansion

REV7 advances ORBIT LANG CORE to 0.7.12 while keeping the language release at 0.7.12-dev. It extends the existing filesystem support with directory listings, line-based text I/O, regular-file checks, path composition and decomposition, absolute/normalized paths, file copying and path renaming. REV6 UTF-8 string features remain available. See `docs/REV7_FILESYSTEM_AND_PATHS.md`, `CHANGELOG_0_7_12_REV7.md` and run `examples/filesystem_rev7.orb`.

## 0.7.12-dev REV8 Stage 1–3 — Iteration, Match and Typed Arrays

REV8 Stage 1 adds `for-in` iteration over arrays and UTF-8 strings while preserving the existing C-style `for` loop. Stage 2 adds statement-form `match (value)` with integer (including negative) and string literal patterns plus `_` as the optional final default arm. Stage 3 preserves known element types through `get`, `pop`, and `remove`, propagates type metadata through common array-producing functions, and refines it after `push`, `insert`, `set`, and direct indexed assignment. Unknown or heterogeneous arrays safely retain `any`. Each match arm has its own block scope; duplicate patterns, invalid selector/pattern types, and arms after `_` are rejected. A match with no matching arm and no `_` does nothing. See `docs/REV8_FOR_IN.md`, `docs/REV8_MATCH.md`, `docs/REV8_TYPED_GET.md`, and run `examples/for_in_rev8.orb`, `examples/match_rev8.orb`, and `examples/typed_get_rev8.orb`.

## 0.7.6 language additions

- `array` values with `[ ... ]` literals, zero-based indexing and mutation.
- Collection helpers: `array`, `len`, `push`, `pop`, `get`, `set`, `insert`, `remove`, `has`, `clear`, `contains` and `index_of`.
- `struct` declarations with named fields, nested structures, field reads and field assignment.
- `enum` declarations with named variants and value comparisons.
- Runtime checks for invalid indexes, unknown enum variants, missing/duplicate/unknown structure fields and incompatible structure field values.

The 0.7.12 development changes are recorded in `CHANGELOG_0_7_12.md`; REV7 CORE 0.7.12 filesystem/path changes are recorded in `CHANGELOG_0_7_12_REV7.md` and `docs/REV7_FILESYSTEM_AND_PATHS.md`; REV6 CORE 0.7.11 changes and verification are recorded in `CHANGELOG_0_7_12_REV6.md`, `docs/REV6_CORE_EXPANSION.md` and `docs/REV6_VERIFICATION.md`; REV3 package-relative path behaviour is documented in `CHANGELOG_0_7_12_REV3.md`; REV4 runtime, profiler, resource monitor and optimization changes are documented in `CHANGELOG_0_7_12_REV4.md`. Read `docs/ORBIT_PROFILER_0_1.md`, `docs/ORBIT_RESOURCE_MONITOR_0_1.md` and `docs/ORBIT_OPTIMIZATION_0_1.md`, and try `examples/profiler_resource_demo.orb`. Try `examples/asset_engine_012.orb` and read `docs/ORBIT_ASSET_ENGINE_0_1.md`. The OG-3D depth demo remains in `examples/og3d_depth_demo.orb`. The design proposal is retained as historical planning context. The 0.7.10 semantic analyzer guide is in `docs/SEMANTIC_ANALYZER_0_7_10.md`. The 0.7.9 lexer/parser guide is in `docs/LEXER_PARSER_0_7_9.md`. The 0.7.7 language guide is in `docs/LANGUAGE_CORE_0_7_7.md` (historical reference); the 0.7.6 guide is retained for historical reference. The main data-types example is `examples/data_types_076.orb`.

## Requirements

- CMake 3.20+
- C++20 compiler
- Internet access on the first CMake configure if SDL3 is not already installed

### MSYS2 UCRT64

Install the compiler and build tools:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-make
```

SDL3 handling:
- If SDL3 is already installed, CMake uses that package.
- Otherwise CMake fetches the pinned SDL3 3.4.18 source archive and builds it with ORBIT.

## Build

From the project root in MSYS2 UCRT64:

```bash
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

For compiler-core and engine regression tests without SDL3, configure a separate build directory:

```bash
cmake -S . -B build-core -G "MinGW Makefiles" -DORBIT_BUILD_FULL_RUNTIME=OFF
cmake --build build-core -j4
ctest --test-dir build-core --output-on-failure
```

`ORBIT_BUILD_FULL_RUNTIME` defaults to `ON`; the normal build and GUI behavior are unchanged. The `OFF` mode builds the compiler CLI with graphics stubs and ten SDL-independent test targets, including SSA and backend contract tests. Graphics execution is disabled in this mode.

## Start ORBIT TERMINAL

```bash
./build/orbitc.exe
```

Or start the terminal explicitly:

```bash
./build/orbitc.exe shell
```

Useful terminal commands:

```text
help
version
pwd
dir
cd <folder>
new file main.orb
new project MyProject
edit main.orb
append main.orb
run main.orb
check main.orb
tokens main.orb
eval sqrt(144)
exit
```

The line editor accepts source lines until `.save`. Use `.cancel` to discard changes. `.clear` clears the edit buffer. The current editor is intentionally simple; it is not a full-screen editor with cursor navigation.

## Run a file without the terminal

```bash
./build/orbitc.exe version
./build/orbitc.exe check examples/stdlib_0_7.orb
./build/orbitc.exe run examples/stdlib_0_7.orb
```

## User-defined commands

`command` is an alias for `fn`. It declares an ordinary ORBIT function, including typed parameters and an optional return type:

```rust
command greet(name: string) {
    print("Hello, " + upper(name));
}

fn main() -> int {
    greet("orbit");
    return 0;
}
```

## Standard built-ins

| Function | Purpose |
|---|---|
| `abs(x)` | Absolute value |
| `sqrt(x)` | Square root |
| `pow(a, b)` | Power |
| `sin(x)`, `cos(x)`, `tan(x)` | Trigonometry in radians |
| `log(x)`, `log10(x)`, `exp(x)`, `hypot(x, y)` | Logarithms, exponent, hypotenuse |
| `floor(x)`, `ceil(x)`, `round(x)` | Rounding |
| `min(a, b)`, `max(a, b)` | Numeric bounds |
| `len(text)` | UTF-8 code-point count for strings; element count for arrays |
| `upper(text)`, `lower(text)` | ASCII case conversion |
| `contains(text, part)` | Substring check |
| `starts_with(text, prefix)`, `ends_with(text, suffix)` | Prefix/suffix checks |
| `replace(text, old, new)` | Replace all occurrences |
| `to_int(value)`, `to_float(value)`, `to_string(value)` | Scalar conversion |
| `random_int(min, max)` | Inclusive random integer |
| `clock_ms()` | Monotonic milliseconds for elapsed-time measurements |

See `docs/STDLIB_0_7.md` and `docs/TERMINAL_0_1.md` for details.


## ORBIT GRAPHICS 0.2
OL bundles OG 0.2. See `examples/graphics_02_demo.orb` for a geometry and RGBA example.

## ORBIT APP ENGINE 0.2

ORBIT LANG 0.7.6-dev includes the ORBIT APP ENGINE package manager and the namespaced SDL3 window API. See `docs/ORBIT_APP_ENGINE_0_1.md` for the `.oapp` manifest format and terminal commands (`app create`, `app list`, `app info`, `app validate`, `app run`), and `docs/ORBIT_APP_ENGINE_0_2.md` for `og_window.*`.


## ORBIT LANG 0.7.6-dev

See `CHANGELOG_0_7_2.md` for new terminal commands and runtime APIs. To try the local LM Studio integration, start its local server on port 1234 and run `app run OrbitAI` from ORBIT TERMINAL. See `docs/ORBIT_AI_CONNECT_0_1.md`.


## ORBIT APP ENGINE 0.2

The 0.7.6 development build retains and integrates the namespaced SDL3 window API `og_window.*`. See `docs/ORBIT_APP_ENGINE_0_2.md` for the API and example. Legacy `gfx_*` calls remain supported.


## ORBIT GRAPHICS 3D 0.1 (historical)

ORBIT LANG 0.7.6-dev originally included the first perspective 3D API under the `og3d.` namespace. It renders wireframe geometry into an existing `og_window` window using the SDL3 renderer.

| API | Arguments | Purpose |
|---|---|---|
| `og3d.camera(window, x, y, z, yaw, pitch, fov)` | 7 | Set camera position, yaw/pitch in degrees, and field of view |
| `og3d.line(window, x1, y1, z1, x2, y2, z2, r, g, b)` | 10 | Project and draw a 3D line |
| `og3d.cube(window, x, y, z, size, r, g, b)` | 8 | Draw a wireframe cube centered at the given position |

Coordinates use positive Z as the forward direction. This historical first version was wireframe-only. See `docs/ORBIT_GRAPHICS_3D_0_1.md` and `examples/og3d_cube.orb`.

## ORBIT GRAPHICS 3D 0.2 (development stage 1)

The 0.7.11 development build adds filled triangles and cubes with a per-window Z-buffer. It also adds depth-tested 3D lines and the following controls:

| API | Arguments | Purpose |
|---|---:|---|
| `og3d.triangle(...)` | 13 | Filled 3D triangle with depth testing |
| `og3d.solid_cube(...)` | 8 | Filled cube made from 12 triangles |
| `og3d.set_render_distance(window, distance)` | 2 | Set far clipping distance |
| `og3d.set_wireframe(window, enabled)` | 2 | Toggle wireframe representation for `solid_cube` |
| `og3d.set_vsync(window, enabled)` | 2 | Toggle renderer VSync |
| `og3d.set_fps_limit(window, fps)` | 2 | Set presentation cap; zero disables it |

The color/depth buffer is allocated lazily, isolated per window, and limited to 16 megapixels. Flat RGB is supported; texture mapping, lighting, materials, mesh assets and the ORBIT ASSET ENGINE are planned for later stages. See `docs/ORBIT_GRAPHICS_3D_0_2.md`, `CHANGELOG_0_7_11.md` and `examples/og3d_depth_demo.orb`.


## ORBIT LANG 0.7.6-dev — Full Integration

0.7.6 combines the application package manager (`.oapp`), ORBIT APP ENGINE 0.2 window API, ORBIT GRAPHICS 0.2, and OG-3D 0.1 in one source tree. The existing `app create`, `app list`, `app info`, `app validate`, and `app run` commands are retained.

### New core language features

- `const name: type = value;` declares an immutable constant. `let` remains supported as an immutable local declaration; `var` remains mutable.
- `loop { ... }` runs a block until `break`, `return`, or a runtime limit is reached. `continue` skips to the next iteration.
- `sin1000(degrees)` and `cos1000(degrees)` return fixed-point trigonometric values scaled by 1000.
- `lerp(a, b, t)` interpolates between two numeric values; `map_range(value, in_min, in_max, out_min, out_max)` maps between numeric ranges.
- `sign`, `is_finite`, `is_even`, and `is_odd` add numeric helpers.
- `assert(condition, message)` reports a runtime error when the condition is false.
- `count`, `pad_left`, and `pad_right` add string utilities.
- `file_size`, `file_delete`, `make_dir`, and `is_dir` add filesystem helpers.

See `docs/LANGUAGE_CORE_0_7_6.md`, `examples/language_features_076.orb`, and `examples/og3d_animation_075.orb`.


## ORBIT LANG CORE 0.7.6-dev — Data Types

The 0.7.6 core adds dynamic arrays, named structures and enumerations. Arrays support literals (`[1, 2, 3]`), zero-based indexing and mutation (`items[0] = 9`). Collection helpers include `array`, `len`, `push`, `pop`, `get`, `set`, `insert`, `remove`, `has`, `clear`, `contains` and `index_of`.

`struct` declares named fields and values are constructed with named initializers such as `Vec2 { x: 10, y: 20 }`. Fields can be read and assigned with dot notation, including nested structures. Every field is required and field types are checked at construction. `enum` declares finite variants, for example `State.Running`; enum values can be compared with `==` and `!=`.

See `docs/LANGUAGE_CORE_0_7_6.md` and run `./build/orbitc run examples/data_types_076.orb` for a complete example.


## ORBIT LANG 0.7.7-dev — ORBIT INPUT 0.1

0.7.7 adds SDL3-backed keyboard and mouse input for `og_window.*` windows. Use `og_input.key_down(window, "W")` for held keys, `og_input.key_pressed(window, "Space")` for a fresh press, `og_input.mouse_x(window)` / `mouse_y(window)` for cursor coordinates, and `mouse_down` / `mouse_pressed` for mouse buttons. Call `og_window.poll(window)` once per frame before reading input. See `docs/ORBIT_INPUT_0_1.md` and `examples/input_demo_077.orb`.

Language refinements: `type_of` now returns enum type names, `has_index` explicitly checks array index existence, and structure string output is sorted alphabetically. `clear` returns the old length; `remove` returns the removed value. Nested array indexing and assignment are covered by regression tests.

## ORBIT LANG 0.7.12-dev — Asset Engine 0.1

This release adds reusable triangle mesh assets and instances. Revision 2 extends the same 0.7.12 line with deep cloning, vertex editing, geometry reset and mesh counters; it keeps `.orbasset` v1 compatibility. See `docs/ORBIT_ASSET_ENGINE_0_1.md` for the API, file format and current limitations. New mesh-editing example: `examples/asset_mesh_edit_012.orb`.


## ORBIT LANG 0.7.12-dev — REV4 Runtime & Optimization

REV4 adds interpreter-local profiling, estimated application resource accounting, array capacity controls, reference-cycle rejection for mutable containers, and optimized native runtime build configuration. See the three REV4 guides in `docs/` and the pre-0.8 IDE readiness plan in `docs/PRE_0_8_IDE_READINESS.md`.



### REV8 Stage 4 collection additions

- `array_find(values, value)` returns the first matching index or `-1`.
- `array_sort(values)` returns a sorted copy of a homogeneous numeric or string array.
- Stage 5 adds `array_map(values, "function_name")` and `array_filter(values, "predicate_name")`.
- See `examples/array_utilities_rev8.orb`, `examples/array_transforms_stage5.orb`, and the REV8 collection guides in `docs/`.


## REV9 Stage 7 — Source Modules

Use `import helpers.text;` to load `helpers/text.orb` (or `helpers/text/mod.orb`) relative to the importing source or project search roots. The loader also searches the project `modules/` and `stdlib/` directories. Imports are loaded once, in dependency order. Cycles and missing modules produce source-located diagnostics. The first revision deliberately uses a shared global namespace; module aliases and qualified names are future work.

Example layout:

```text
project/
  main.orb
  helpers/
    text.orb
```

`main.orb` may contain `import helpers.text;`. The imported file can declare functions, structures and enums, which become available to the entry program.

Try the module system with `orbitc run examples/module_demo/main.orb`. See `docs/REV9_MODULE_SYSTEM.md` for import syntax, resolution order and current limitations.

## REV10 tooling and UI examples

```bash
./build/orbitc.exe ast examples/module_demo/main.orb
./build/orbitc.exe format examples/module_demo/main.orb
./build/orbitc.exe diagnostics examples/ui_demo.orb
./build/orbitc.exe run examples/ui_demo.orb
```

`format` writes to stdout; redirect to a separate file if you want to review the result before replacing source. `import ui;` exposes the immediate-mode ORBIT UI 0.1 helpers.


## REV12 stability and IR preparation

The IR API is available to C++ compiler components through `orbit/ir/ir.hpp`. REV12 strengthens its verifier and documents control-flow requirements; it remains an independent representation and the existing `run` command still uses the interpreter. The prerequisites and proposed lowering boundary are documented in `docs/ORBIT_IR_LOWERING_PLAN.md`. Run the independent checks with `ctest --test-dir build --output-on-failure`.

Launch ORBIT STUDIO 0.2 from the project root:

```powershell
.\build\orbitc.exe run apps/OrbitStudio/main.orb
```

The editor supports basic text entry and line editing through `og_input.text_input`, Save (F9), Reload (F7), and caret navigation. It remains an early editor: no selection, undo/redo, syntax highlighting, integrated process execution or full Unicode font rendering yet.

REV11 implementation verification is recorded in `docs/REV11_VERIFICATION.md`. REV12 changes and checks are recorded in `docs/REV12_VERIFICATION.md` and `CHANGELOG_0_7_12_REV12.md`.


## REV14 — IR stabilization and optimizer foundation

REV14 adds `orbit::ir::optimize`, which verifies its input and output, performs
safe scalar constant folding, simplifies constant conditional branches, and
removes unused pure instructions. Integer overflow and undefined division
cases are not folded. The pass is intentionally conservative and does not yet
implement CFG cleanup, full dominance/data-flow analysis, loop optimization,
or target-specific optimization.

ORBIT TERMINAL 0.4 adds `compiler version`, `compiler targets`,
`compiler ir <file>` and `compiler optimize <file>`. These commands use the
compiler frontend and IR APIs directly; they do not spawn another `orbitc`
process. `compiler targets` explicitly reports that no native target is
configured yet. The interpreter remains the execution path for `run`.

See `docs/ORBIT_IR_0_2_REV14.md` and `CHANGELOG_0_7_12_REV14.md`.

## REV13 AST-to-IR foundation

REV13 adds `orbit::ir::AstToIRLowering` and the `orbitc ir <file>` command. The
supported subset includes typed scalar function signatures, forward and nested
function calls, initialized locals, string literals, arithmetic and comparisons,
logical negation, short-circuit `&&` / `||`, mutable `var` storage and assignment,
`if`/`else`, `while`, C-style `for`, `loop`, `break`/`continue`, integer/string
`match`, and returns. Every candidate module is passed through the IR verifier
before being printed. Unsupported syntax is rejected explicitly. Try:

```sh
orbitc ir examples/ir_lowering_rev13.orb
```

The public AST still represents statement/expression details through token
ranges, so this is a transitional lowering boundary rather than the final typed
AST design. At the REV13 baseline, `for-in`, arrays, structures, enums, field/index
access, and richer match patterns were unsupported by lowering. REV14.1 adds
array literals/indexing/length and array `for-in`; struct/enum lowering remains
future work. IR execution and native code generation are not implemented.
`orbitc run` continues to execute through the existing interpreter.
See `docs/REV13_AST_TO_IR_FOUNDATION.md` and `docs/ORBIT_REV14_1_LANGUAGE_FEATURES.md`.


## REV14.1 — language collections and data types

REV14.1 adds regression coverage for interpreter arrays, array and string `for-in`,
nested structures, and enum values. IR lowering now supports homogeneous array literals,
array indexing and indexed assignment, `len` for arrays/strings, and array-based
`for-in` loops. Array element types are retained in IR and checked by the verifier.

The interpreter already contains additional array utilities (`push`, `pop`, `insert`,
`remove`, sorting, slicing, joining, and related helpers); these remain interpreter
features and are not all lowered to IR yet. Struct/enum declarations and member access
remain interpreter-supported but are not yet supported by AST-to-IR lowering. Native
code generation remains unavailable. See `docs/ORBIT_REV14_1_LANGUAGE_FEATURES.md`.


## Current development revision


## REV14.2 — typed data types and string iteration

REV14.2 adds module-level IR definitions for structures and enumerations, typed struct construction and field access/mutation, enum variant construction, and UTF-8 code-point string iteration in `for-in`. `string.get` is a new typed IR operation; `length` on strings follows the interpreter code-point count contract. The verifier validates struct fields and enum variants against module type definitions. The optimizer may remove unused pure reads/constructions while preserving field writes.

Examples: `examples/struct_enum_ir_rev14_2.orb` and `examples/string_for_in_ir_rev14_2.orb`. IR generation remains separate from IR execution and native code generation.

## 0.7.14-dev REV4 — Machine IR foundation

REV4 introduces the first explicit Machine IR layer between verified ORBIT IR and a future native code generator.

- `orbitc machine-ir <file> <triple>` runs scalar SSA promotion and optimization, checks the current backend subset, then prints Machine IR.
- Machine IR currently represents scalar constants, arithmetic, comparisons, branches, returns, and virtual registers.
- PHI nodes are removed by splitting predecessor edges and emitting parallel copies. Copy cycles use temporary virtual registers.
- A Machine IR verifier checks register references/types, instruction operands, branch targets and terminators. CFG liveness is computed, conservative live intervals are reported, and a target-aware linear-scan allocator assigns integer/XMM registers with aligned spill slots and callee-saved tracking. The reported spill area is not yet the complete ABI stack frame.
- `set(array, index, value)` now lowers to the existing `array.set` instruction in ORBIT IR. This does not imply that arrays are part of the current scalar Machine IR/native backend subset.

**Limitations:** REV4 does not emit x86-64 instructions, assembly, COFF/ELF object files, or `.exe` files. Calls, strings, arrays, aggregates, math intrinsics, FFI, instruction selection, instruction encoding, object emission, and linking remain outside the first Machine IR subset.


## Current revision status — REV9.4.2

REV9.4.1 introduced a configurable IR instruction budget for the command-line runner. REV9.4.2 adds opt-in per-opcode and per-function profiling with elapsed-time diagnostics. Run `orbitc run-ir <file> --profile`; combine it with `--max-instructions N` when needed. Profile output is written to stderr so normal program output stays clean. See `CHANGELOG_0_7_14_REV9_4_2.md` and `docs/REV9_4_2_IR_PROFILING.md`. The remainder of the historical REV9.2 capability notes below is retained as historical documentation.
