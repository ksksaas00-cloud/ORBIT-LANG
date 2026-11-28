# ORBIT LANG REV10 — AST, formatter and diagnostics

REV10 introduces the first public tooling surface intended for editor integrations.

## AST API

C++ consumers can include `orbit/ast.hpp`, construct `orbit::AstBuilder` from the existing token vector, and call `build()`. Nodes expose:

- `kind` and declaration `name`;
- `SourceLocation`;
- inclusive `firstToken` / `lastToken` indices into the original token vector;
- child nodes for declarations, blocks, statements and expression token ranges.

`writeAstJson(node, tokens, out)` emits a JSON representation. The AST is deliberately token-backed in REV10: expression nodes preserve token ranges rather than claiming a fully typed expression tree. This keeps the existing parser/runtime pipeline intact while providing a stable inspection surface for ORBIT STUDIO.

## CLI tooling

```text
orbitc ast <file>
orbitc format <file>
orbitc diagnostics <file>
```

- `ast` loads imports, validates syntax, and prints the structural AST as JSON.
- `format` formats the selected source file to stdout and retains line/block comments. It does not overwrite the input file.
- `diagnostics` runs syntax and semantic analysis and prints a JSON array. Each entry contains `code`, `severity`, `message`, `file`, `line`, and `column`. `ORB0001` is the initial general compiler-diagnostic code; finer diagnostic categories will be introduced without changing the JSON shape.

## Formatter scope

The formatter is token-driven and intentionally conservative. It normalizes indentation and spacing, preserves comments and does not rewrite source files. It is an initial formatter rather than a complete style engine; complex brace initializers and unusual comment placement should be reviewed before accepting the output.

## Regression covered

The REV10 test executable covers AST construction/JSON serialization, formatting and comment retention, and module resolution from a nested entry point into a project-level `stdlib/` directory.
