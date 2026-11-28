# ORBIT LANG 0.7.12-dev — REV10

- Added a public token-backed structural AST API (`orbit/ast.hpp`) with declaration, block, statement and expression-range nodes.
- Added JSON AST serialization and the `orbitc ast <file>` command.
- Added conservative token-based source formatting and `orbitc format <file>`; comments are retained and input files are never overwritten.
- Added JSON diagnostics output through `orbitc diagnostics <file>` with source file, line, column, severity and code fields.
- Added `og_window.text` for drawing text in the same SDL3 renderer as the namespaced window API.
- Added ORBIT UI 0.1 (`import ui;`) with label, panel, button, checkbox and progress widgets, plus `examples/ui_demo.orb`.
- Fixed project-root discovery for source files nested under directories such as `examples/`, so imports can resolve project-level `stdlib/` and `modules/` folders.
- Added REV10 regression tests for AST/JSON, formatter comment retention and nested module search paths.

Verification notes are recorded in `docs/REV10_VERIFICATION.md`; full SDL3-linked rendering still requires the normal target-toolchain build and runtime check.
