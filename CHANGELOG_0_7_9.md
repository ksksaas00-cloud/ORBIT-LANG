# ORBIT LANG 0.7.9-dev — Lexer / Parser

## Lexer

- Made `Lexer::scanTokens()` idempotent: repeated calls return the original token stream instead of appending duplicate tokens and EOF markers.
- Kept source locations attached to every token and diagnostic.

## Parser

- Replaced token-skipping statement checks with recursive-descent syntax validation.
- Added expression grammar with explicit precedence: assignment, `||`, `&&`, equality, comparison, addition/subtraction, multiplication/division/modulo, unary operators, and postfix operations.
- Validates function calls and argument lists, member access, array indexing, array literals, and structure initializers.
- Validates conditions, loop clauses, variable initializers, return expressions, and expression statements.
- Detects invalid assignment targets and duplicate function parameters.
- Improved statement-level recovery so malformed expressions do not prevent later statements from being checked.
- The parser validates the existing token stream; it does not yet build an AST. The semantic analyzer and interpreter continue to consume the original tokens.

## Tests

- Added parser tests for valid nested expressions and declarations.
- Added negative tests for missing operands, malformed call arguments, empty conditions, invalid assignment targets, malformed arrays, and duplicate parameters.
- Added a lexer idempotence test.
