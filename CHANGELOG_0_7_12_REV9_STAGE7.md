# ORBIT LANG 0.7.12-dev — REV9 Stage 7: Module System

REV9 adds the first real source-module loader while retaining the existing lexer, parser, semantic analyzer, interpreter and terminal architecture.

## Added
- Dependency-first loading for `import module.path;` declarations.
- Resolution beside the importing file, in the project root, and under `modules/` and `stdlib/`.
- Support for `module/path.orb`, `module/path/mod.orb` and `module/path/main.orb` layouts.
- Load-once behavior for repeated imports and shared dependencies.
- Cyclic-import detection and a 256-module graph safety limit.
- Source-file identity on token locations, so diagnostics can point to imported files.
- Shared module loading in `orbitc run`, `orbitc check`, and ORBIT TERMINAL file commands.
- Compatibility for existing virtual standard imports: `std.io`, `std.math`, `std.string`, `std.json`, `std.net`, `std.time`, and `std.system`.

## Compatibility and current limits
- Existing language syntax and runtime execution model are unchanged.
- Imported declarations currently share one global namespace.
- Namespace-qualified calls, aliases, selective imports, package manifests and binary modules are not part of this stage.
- Import declarations remain top-level declarations.
