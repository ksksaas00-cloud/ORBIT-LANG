# ORBIT LANG 0.7.10 — Semantic Analyzer

## Delimiter-aware expression analysis

Semantic analysis reads the token stream after lexical and syntax validation. Expression boundaries must account for all three delimiter pairs:

- `(...)` — grouping and function calls
- `{...}` — structure initializers and blocks
- `[...]` — array literals and indexing

A comma separates arguments only when it is at the outer call's top level. Commas nested inside a structure literal, array literal, or nested function call belong to that nested expression.

## Function calls

The same argument-range scanner is used for standard built-ins, graphics built-ins, namespaced APIs, and user-defined functions. This keeps arity checks and user-function parameter checks consistent.

For example, the following call has three arguments, not four:

```orb
insert(items, 0, Point { x: 10, y: 20 });
```

## Function return types

Return-expression scanning now skips nested structure and array literals before identifying the end of a `return` statement. Expression-statement scanning does the same, preventing a structure literal's closing brace from being mistaken for the function body's closing brace.

Both ordinary functions and `main` retain their declared return types during semantic checks:

```orb
fn calculate() -> int {
    return 42;
}

fn main() -> int {
    return 0;
}
```

## Architecture

The parser continues to validate syntax without producing an AST. The semantic analyzer continues to operate on the token stream; this release fixes delimiter handling within that existing architecture rather than introducing an AST migration.
