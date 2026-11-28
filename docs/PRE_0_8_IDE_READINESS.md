# ORBIT LANG — preparation for 0.8.0 and an ORBIT IDE

The 0.8.0 target is an ecosystem milestone, not just another syntax bump. A VS Code-like IDE written in ORBIT LANG will need stable language tooling and GUI foundations before editor features are practical.

## Foundations already present in 0.7.12

- Lexer, parser and semantic validation.
- Runtime diagnostics with source locations.
- Functions, arrays, structures and enums.
- File and directory helpers in the standard built-ins.
- ORBIT APP packages with a package-relative working directory.
- OG 2D and OG-3D rendering, input polling and reusable mesh assets.
- REV4 profiling counters, resource estimates and array-capacity controls.
- REV6 CORE 0.7.11 UTF-8 string utilities, Unicode-aware trimming/case mapping and character classifiers.
- REV7 CORE 0.7.12 extended filesystem and path operations, including line-based text I/O and deterministic directory listing.

## Gaps to close before 0.8.0

1. **Module system:** the REV9 Stage 7 loader now resolves source imports, builds a dependency-first load order, suppresses repeated loads, detects cycles and searches project module paths. Namespace-qualified calls, aliases and package manifests remain future work.
2. **Tooling interface:** machine-readable diagnostics, stable error codes, token/AST inspection and a formatter. These are prerequisites for reliable editor highlighting and inline errors.
3. **Editor UI foundations:** text input, clipboard integration, scrollable panels, layout/widgets, file dialogs and reliable keyboard focus. The current graphics APIs are low-level drawing APIs, not a complete desktop UI toolkit.
4. **Debugging:** breakpoints, stepping, variable inspection and a debugger protocol that an IDE can consume.
5. **Build and project tools:** project manifests, incremental builds, dependency metadata and reproducible packaging.
6. **Runtime hardening:** regression tests, memory-accounting calibration, real SDL integration tests, crash diagnostics and compatibility guarantees.

## Suggested sequence while keeping the 0.7.12 line

- REV5: runtime and language expansion, UTF-8 string/collection support and fuzz-test groundwork.
- REV6: ORBIT LANG CORE 0.7.11 — runtime/string correctness, character utilities, regression coverage and compatibility hardening.
- REV7: ORBIT LANG CORE 0.7.12 — filesystem/path expansion, line-based text I/O and regression coverage.
- REV8: major language expansion — a deliberately large, coordinated addition of core language capabilities, standard-library APIs and examples. Keep it focused on language power and consistency rather than IDE-only tooling.
- REV9 (Stage 7, implemented): module/import resolution, dependency graph, cycle detection and package search paths. Namespace qualification remains deferred.
- REV10: AST/tooling API, structured diagnostics, token inspection and source formatter.
- REV11: text editing primitives and reusable GUI widgets.
- REV12: debugger hooks, breakpoints, stepping and variable inspection.
- REV13: project build/package workflow and compatibility suite.
- REV14–REV20: performance, documentation, ecosystem integration, stress testing and final stabilization.

Only promote to 0.8.0 after the tooling, UI, runtime and compatibility gates have been tested on the supported Windows toolchain.


## REV9 — Module System (Stage 7)

REV9 introduces dependency-first source-module loading for `import module.path;` declarations. A module path resolves to `.orb` files beside the importing file, in the project root, or under `modules/` and `stdlib/`; directory modules may use `mod.orb` or `main.orb`. Imported modules are loaded once, dependencies are loaded before dependants, and cyclic imports are rejected. The initial module model shares a global declaration namespace; aliases and qualified calls are intentionally deferred. See `docs/REV9_MODULE_SYSTEM.md`. Existing built-in standard imports (`std.io`, `std.math`, `std.string`, `std.json`, `std.net`, `std.time`, `std.system`) remain virtual and preserve compatibility.

The CLI and ORBIT TERMINAL `run`, `check`, and `tokens` commands use the same loader. Source locations retain their originating file path so diagnostics from imported files identify the correct source. The loader caps a dependency graph at 256 source modules.

## REV8 Stage 5 progress

Stage 5 adds callback-based `array_map` and `array_filter`. Callbacks are named user functions passed as strings, each accepting one argument and returning a value. First-class function values and lambda syntax remain future work; callback return-type inference is also deferred, so transformed arrays are statically typed as `any` for now.

Try the Stage 7 example with `orbitc run examples/module_demo/main.orb`.
