# ORBIT LANG 0.7.10-dev — Semantic Analyzer

## Fixed

- Made function-call argument splitting delimiter-aware. Commas inside structure initializers, array literals, and nested calls no longer count as separators of the outer call.
- Applied the same argument scanner to standard built-ins, graphics built-ins, namespaced APIs, and user-defined function calls.
- Made semantic traversal of expression statements respect nested parentheses, braces, and brackets. A structure initializer's closing brace no longer closes the surrounding function scope.
- Made return-expression scanning delimiter-aware so a structure or array literal in a return expression is not mistaken for the end of the function body.
- Preserved declared return types such as `-> int` while analyzing statements that contain structure literals.

## Regression coverage

- `insert(a, 0, P { x: 1, y: 2 })` is accepted as exactly three arguments.
- `main() -> int` continues to validate `return 0` after a structure initializer.
- Ordinary `fn f() -> int` and `fn main() -> int` return annotations are both checked.
- A multi-field structure literal passed to a user-defined function is treated as one argument.
- Nested structure and array argument expressions are covered.

## Validation

- Compiled the lexer, parser, diagnostic engine, and semantic analyzer with GCC C++20 and warning flags.
- Ran eight isolated positive semantic regression cases and one negative arity case; all passed.
- Full CMake/CTest validation remains to be run in the user's MSYS2 UCRT64 environment because SDL3 dependency configuration did not complete in this environment.
