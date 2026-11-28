# ORBIT LANG 0.7.9 — Lexer and Parser

## Lexer behavior

The lexer converts source text into `Token` objects. Each token stores its kind, original lexeme, byte offset, line, and column. The final token is always `EndOfFile`.

`scanTokens()` is idempotent. Calling it more than once on the same lexer returns the same token sequence and does not append duplicate tokens.

The lexer recognizes identifiers, integer and decimal literals, strings, language keywords, punctuation, arithmetic and comparison operators, logical `&&` / `||`, line comments (`//`), and block comments (`/* ... */`). Unsupported single `&` and `|` characters are reported as lexical errors.

## Expression grammar

The parser validates expressions in this precedence order, from lowest to highest:

1. Assignment: `=`, `+=`, `-=`, `*=`, `/=` (right-associative)
2. Logical OR: `||`
3. Logical AND: `&&`
4. Equality: `==`, `!=`
5. Comparison: `<`, `<=`, `>`, `>=`
6. Addition and subtraction: `+`, `-`
7. Multiplication, division, modulo: `*`, `/`, `%`
8. Unary: `!`, unary `-`
9. Postfix: calls, member access (`.`), array indexing (`[]`)
10. Primary: literals, identifiers, parenthesized expressions, array literals, structure initializers

Examples:

```orb
let result: int = (2 + 3) * 4;
let values: array = [10, 20, 30];
let item: Point = Point { x: values[0], y: 42 };
let allowed: bool = ready && score >= 10 || override;
window.set_title("ORBIT");
```

## Declarations and statements

The parser checks imports, structures, enumerations, function signatures, parameter lists, blocks, variable declarations, return statements, conditionals, `while`, `loop`, `for`, `break`, `continue`, and expression statements.

A `for` loop supports an optional initializer, condition, and increment expression. `if` and `while` require a non-empty parenthesized condition.

Structure fields and enum variants may be separated by commas or semicolons. Duplicate fields, enum variants, and function parameters are diagnosed.

## Error handling

Syntax diagnostics include the source line and column. The parser attempts to recover at statement boundaries and continues checking subsequent statements where possible.

## Current architecture boundary

ORBIT LANG 0.7.9 still uses the existing token-stream architecture. The parser validates syntax but does not produce an abstract syntax tree (AST). Semantic analysis and execution continue to read the original token stream. AST construction and a shared expression representation remain future work.
