# ORBIT LANG REV8 — for-in loops (draft implementation)

## Syntax

```orb
for (item in collection) {
    print(item);
}
```

The existing C-style form remains valid:

```orb
for (var i: int = 0; i < len(items); i += 1) {
    print(items[i]);
}
```

## Semantics

- `collection` must evaluate to an `array` or `string`.
- Arrays are traversed in index order. The runtime takes a shallow snapshot of the array's elements before iteration, so pushes/removals during the loop do not invalidate the active traversal.
- Strings are traversed one UTF-8 code point at a time. Each iteration variable is a `string` containing exactly one encoded code point. Invalid UTF-8 bytes are treated as individual one-byte units, matching the runtime's existing UTF-8 helper policy.
- The iteration variable is immutable inside the loop body.
- The loop variable is scoped to the loop body and is not visible after the loop.
- `break`, `continue`, and `return` use the existing loop-control implementation.
- A one-million-iteration guard matches the existing loop safety limit.
- The body must be a block (`{ ... }`) in REV8.

## Compatibility

The lexer does not reserve `in` as a keyword. The parser recognises it only in the `for (identifier in expression)` position, so existing identifiers named `in` remain possible elsewhere. Existing C-style `for` loops are unchanged.

## Tests

- Array traversal and accumulation.
- UTF-8 string traversal with ASCII, Cyrillic, and a four-byte code point.
- `break` and `continue` inside a for-in body.
- Reject non-array/non-string iterables.
- Ensure the iteration variable is not visible after the loop.
